#include "e1000.h"
#include "../pci/pci.h"
#include "../../arch/x86_64/io.h"
#include "../../mm/pmm.h"
#include "../../mm/vmm.h"

#define PCI_CLASS_NETWORK     0x02U
#define PCI_SUBCLASS_ETHERNET 0x00U
#define PCI_REG_COMMAND       0x04U
#define PCI_CMD_MEMORY_SPACE  0x0002U
#define PCI_CMD_BUS_MASTER    0x0004U

#define E1000_MMIO_VIRT_BASE  0xFFFFFFFF90100000ULL
#define E1000_MMIO_MAP_PAGES  32U

#define E1000_REG_CTRL        0x0000U
#define E1000_REG_STATUS      0x0008U
#define E1000_REG_IMC         0x00D8U
#define E1000_REG_RCTL        0x0100U
#define E1000_REG_TCTL        0x0400U
#define E1000_REG_TIPG        0x0410U
#define E1000_REG_SRRCTL      0x280CU
#define E1000_REG_RDBAL       0x2800U
#define E1000_REG_RDBAH       0x2804U
#define E1000_REG_RDLEN       0x2808U
#define E1000_REG_RDH         0x2810U
#define E1000_REG_RDT         0x2818U
#define E1000_REG_RXDCTL      0x2828U
#define E1000_REG_TDBAL       0x3800U
#define E1000_REG_TDBAH       0x3804U
#define E1000_REG_TDLEN       0x3808U
#define E1000_REG_TDH         0x3810U
#define E1000_REG_TDT         0x3818U
#define E1000_REG_TXDCTL      0x3828U
#define E1000_REG_MTA         0x5200U
#define E1000_REG_RAL         0x5400U
#define E1000_REG_RAH         0x5404U

#define E1000_CTRL_SLU        (1U << 6)
#define E1000_CTRL_RST        (1U << 26)

#define E1000_RCTL_EN         (1U << 1)
#define E1000_RCTL_BAM        (1U << 15)
#define E1000_RCTL_SECRC      (1U << 26)

#define E1000_TCTL_EN         (1U << 1)
#define E1000_TCTL_PSP        (1U << 3)

#define E1000_RXD_STAT_DD     0x01U
#define E1000_TXD_STAT_DD     0x01U
#define E1000_TXD_CMD_EOP     0x01U
#define E1000_TXD_CMD_IFCS    0x02U
#define E1000_TXD_CMD_RS      0x08U

#define E1000_SRRCTL_DESCTYPE_ADV_ONEBUF 0x02000000U
#define E1000_QUEUE_ENABLE    0x02000000U

#define E1000_ADVTXD_DTYP_DATA 0x00300000U
#define E1000_ADVTXD_DCMD_EOP  0x01000000U
#define E1000_ADVTXD_DCMD_IFCS 0x02000000U
#define E1000_ADVTXD_DCMD_RS   0x08000000U
#define E1000_ADVTXD_PAYLEN_SHIFT 14

#define E1000_DESC_COUNT      16U
#define E1000_BUF_SIZE        2048U

struct e1000_rx_desc {
    uint64_t addr;
    uint16_t length;
    uint16_t checksum;
    uint8_t status;
    uint8_t errors;
    uint16_t special;
} __attribute__((packed));

struct e1000_tx_desc {
    uint64_t addr;
    uint16_t length;
    uint8_t cso;
    uint8_t cmd;
    uint8_t status;
    uint8_t css;
    uint16_t special;
} __attribute__((packed));

static volatile uint8_t *nic_mmio = 0;
static int nic_ready_flag = 0;
static int nic_advanced = 0;
static uint8_t nic_mac[6];

static volatile struct e1000_rx_desc *rx_legacy = 0;
static volatile struct e1000_tx_desc *tx_legacy = 0;
static uint64_t rx_desc_phys = 0;
static uint64_t tx_desc_phys = 0;
static uint64_t rx_buf_phys[E1000_DESC_COUNT];
static uint64_t tx_buf_phys[E1000_DESC_COUNT];
static uint8_t *rx_buf_virt[E1000_DESC_COUNT];
static uint8_t *tx_buf_virt[E1000_DESC_COUNT];
static uint16_t rx_index = 0;
static uint16_t tx_index = 0;

static inline uint32_t mmio_read32(uint32_t offset) {
    const volatile uint32_t *reg = (const volatile uint32_t *)(nic_mmio + offset);
    return *reg;
}

static inline void mmio_write32(uint32_t offset, uint32_t value) {
    volatile uint32_t *reg = (volatile uint32_t *)(nic_mmio + offset);
    *reg = value;
}

static void busy_delay(void) {
    for (volatile uint32_t i = 0; i < 2000000U; i++) {
    }
}

static int map_mmio(uint64_t phys_addr) {
    uint64_t *pml4 = vmm_get_kernel_pml4();
    if (pml4 == 0) {
        return -1;
    }
    uint64_t aligned = phys_addr & ~0xFFFULL;
    for (uint64_t i = 0; i < E1000_MMIO_MAP_PAGES; i++) {
        uint64_t flags = PTE_PRESENT | PTE_WRITABLE | PTE_CACHE_DISABLE | PTE_NO_EXECUTE;
        if (vmm_map_page(pml4, E1000_MMIO_VIRT_BASE + (i * PAGE_SIZE), aligned + (i * PAGE_SIZE), flags) != 0) {
            return -1;
        }
    }
    nic_mmio = (volatile uint8_t *)(uintptr_t)(E1000_MMIO_VIRT_BASE + (phys_addr & 0xFFFULL));
    return 0;
}

static int alloc_rings(void) {
    void *rx_phys = pmm_alloc_page();
    void *tx_phys = pmm_alloc_page();
    if (rx_phys == 0 || tx_phys == 0) {
        return -1;
    }
    rx_desc_phys = (uint64_t)(uintptr_t)rx_phys;
    tx_desc_phys = (uint64_t)(uintptr_t)tx_phys;
    rx_legacy = (volatile struct e1000_rx_desc *)vmm_phys_to_virt(rx_desc_phys);
    tx_legacy = (volatile struct e1000_tx_desc *)vmm_phys_to_virt(tx_desc_phys);

    uint8_t *rx_bytes = (uint8_t *)rx_legacy;
    uint8_t *tx_bytes = (uint8_t *)tx_legacy;
    for (size_t i = 0; i < PAGE_SIZE; i++) {
        rx_bytes[i] = 0;
        tx_bytes[i] = 0;
    }

    for (uint16_t i = 0; i < E1000_DESC_COUNT; i++) {
        void *rxb = pmm_alloc_page();
        void *txb = pmm_alloc_page();
        if (rxb == 0 || txb == 0) {
            return -1;
        }
        rx_buf_phys[i] = (uint64_t)(uintptr_t)rxb;
        tx_buf_phys[i] = (uint64_t)(uintptr_t)txb;
        rx_buf_virt[i] = (uint8_t *)vmm_phys_to_virt(rx_buf_phys[i]);
        tx_buf_virt[i] = (uint8_t *)vmm_phys_to_virt(tx_buf_phys[i]);
        for (size_t b = 0; b < PAGE_SIZE; b++) {
            rx_buf_virt[i][b] = 0;
            tx_buf_virt[i][b] = 0;
        }
    }
    return 0;
}

static void read_mac(void) {
    uint32_t ral = mmio_read32(E1000_REG_RAL);
    uint32_t rah = mmio_read32(E1000_REG_RAH);
    nic_mac[0] = (uint8_t)(ral & 0xFFU);
    nic_mac[1] = (uint8_t)((ral >> 8) & 0xFFU);
    nic_mac[2] = (uint8_t)((ral >> 16) & 0xFFU);
    nic_mac[3] = (uint8_t)((ral >> 24) & 0xFFU);
    nic_mac[4] = (uint8_t)(rah & 0xFFU);
    nic_mac[5] = (uint8_t)((rah >> 8) & 0xFFU);
    if ((nic_mac[0] | nic_mac[1] | nic_mac[2] | nic_mac[3] | nic_mac[4] | nic_mac[5]) == 0) {
        nic_mac[0] = 0x52;
        nic_mac[1] = 0x54;
        nic_mac[2] = 0x00;
        nic_mac[3] = 0x12;
        nic_mac[4] = 0x34;
        nic_mac[5] = 0x56;
        mmio_write32(E1000_REG_RAL, (uint32_t)nic_mac[0] | ((uint32_t)nic_mac[1] << 8) |
                                      ((uint32_t)nic_mac[2] << 16) | ((uint32_t)nic_mac[3] << 24));
        mmio_write32(E1000_REG_RAH, (uint32_t)nic_mac[4] | ((uint32_t)nic_mac[5] << 8) | (1U << 31));
    }
}

static void setup_legacy_rings(void) {
    for (uint16_t i = 0; i < E1000_DESC_COUNT; i++) {
        rx_legacy[i].addr = rx_buf_phys[i];
        rx_legacy[i].status = 0;
        tx_legacy[i].addr = tx_buf_phys[i];
        tx_legacy[i].status = E1000_TXD_STAT_DD;
    }
    mmio_write32(E1000_REG_RDBAL, (uint32_t)rx_desc_phys);
    mmio_write32(E1000_REG_RDBAH, (uint32_t)(rx_desc_phys >> 32));
    mmio_write32(E1000_REG_RDLEN, E1000_DESC_COUNT * 16U);
    mmio_write32(E1000_REG_RDH, 0);
    mmio_write32(E1000_REG_RDT, E1000_DESC_COUNT - 1U);
    mmio_write32(E1000_REG_TDBAL, (uint32_t)tx_desc_phys);
    mmio_write32(E1000_REG_TDBAH, (uint32_t)(tx_desc_phys >> 32));
    mmio_write32(E1000_REG_TDLEN, E1000_DESC_COUNT * 16U);
    mmio_write32(E1000_REG_TDH, 0);
    mmio_write32(E1000_REG_TDT, 0);
}

static void setup_advanced_rings(void) {
    for (uint16_t i = 0; i < E1000_DESC_COUNT; i++) {
        rx_legacy[i].addr = rx_buf_phys[i];
        rx_legacy[i].length = 0;
        rx_legacy[i].checksum = 0;
        rx_legacy[i].status = 0;
        rx_legacy[i].errors = 0;
        rx_legacy[i].special = 0;
        tx_legacy[i].addr = tx_buf_phys[i];
        tx_legacy[i].length = 0;
        tx_legacy[i].cso = 0;
        tx_legacy[i].cmd = 0;
        tx_legacy[i].status = E1000_TXD_STAT_DD;
        tx_legacy[i].css = 0;
        tx_legacy[i].special = 0;
    }
    mmio_write32(E1000_REG_SRRCTL, 2U);
    mmio_write32(E1000_REG_RDBAL, (uint32_t)rx_desc_phys);
    mmio_write32(E1000_REG_RDBAH, (uint32_t)(rx_desc_phys >> 32));
    mmio_write32(E1000_REG_RDLEN, E1000_DESC_COUNT * 16U);
    mmio_write32(E1000_REG_RDH, 0);
    mmio_write32(E1000_REG_RXDCTL, mmio_read32(E1000_REG_RXDCTL) | E1000_QUEUE_ENABLE);
    mmio_write32(E1000_REG_RDT, E1000_DESC_COUNT - 1U);
    mmio_write32(E1000_REG_TDBAL, (uint32_t)tx_desc_phys);
    mmio_write32(E1000_REG_TDBAH, (uint32_t)(tx_desc_phys >> 32));
    mmio_write32(E1000_REG_TDLEN, E1000_DESC_COUNT * 16U);
    mmio_write32(E1000_REG_TDH, 0);
    mmio_write32(E1000_REG_TXDCTL, mmio_read32(E1000_REG_TXDCTL) | E1000_QUEUE_ENABLE);
    mmio_write32(E1000_REG_TDT, 0);
}

static int device_is_e1000e(uint16_t device_id) {
    return device_id == 0x10D3U || device_id == 0x10A4U || device_id == 0x10D5U ||
           device_id == 0x10BFU || device_id == 0x10CBU || device_id == 0x10CCU ||
           device_id == 0x10DEU || device_id == 0x10DFU || device_id == 0x1525U;
}

static int init_device(const struct pci_device *dev) {
    uint16_t command = pci_read_config16(dev->bus, dev->slot, dev->func, PCI_REG_COMMAND);
    command = (uint16_t)(command | PCI_CMD_MEMORY_SPACE | PCI_CMD_BUS_MASTER);
    pci_write_config16(dev->bus, dev->slot, dev->func, PCI_REG_COMMAND, command);

    uint32_t bar0 = dev->bar[0];
    if ((bar0 & 1U) != 0) {
        return -1;
    }
    uint64_t phys = (uint64_t)(bar0 & ~0xFULL);
    if (((bar0 >> 1) & 0x3U) == 2U) {
        phys |= ((uint64_t)dev->bar[1] << 32);
    }
    if (phys == 0 || map_mmio(phys) != 0) {
        return -1;
    }

    nic_advanced = device_is_e1000e(dev->device_id);
    mmio_write32(E1000_REG_IMC, 0xFFFFFFFFU);
    mmio_write32(E1000_REG_CTRL, mmio_read32(E1000_REG_CTRL) | E1000_CTRL_RST);
    busy_delay();
    mmio_write32(E1000_REG_IMC, 0xFFFFFFFFU);
    mmio_write32(E1000_REG_CTRL, mmio_read32(E1000_REG_CTRL) | E1000_CTRL_SLU);
    busy_delay();

    read_mac();
    for (uint32_t i = 0; i < 128U; i++) {
        mmio_write32(E1000_REG_MTA + (i * 4U), 0);
    }

    if (alloc_rings() != 0) {
        return -1;
    }
    if (nic_advanced) {
        setup_advanced_rings();
    } else {
        setup_legacy_rings();
    }

    mmio_write32(E1000_REG_RCTL, E1000_RCTL_EN | E1000_RCTL_BAM | E1000_RCTL_SECRC);
    mmio_write32(E1000_REG_TIPG, 0x0060200AU);
    mmio_write32(E1000_REG_TCTL, E1000_TCTL_EN | E1000_TCTL_PSP | (0x0FU << 4) | (0x3FU << 12));
    rx_index = 0;
    tx_index = 0;
    nic_ready_flag = 1;
    (void)mmio_read32(E1000_REG_STATUS);
    return 0;
}

int e1000_init(void) {
    nic_ready_flag = 0;
    size_t count = pci_get_device_count();
    for (size_t i = 0; i < count; i++) {
        const struct pci_device *dev = pci_get_device(i);
        if (dev == 0) {
            continue;
        }
        if (dev->class_code != PCI_CLASS_NETWORK || dev->subclass_code != PCI_SUBCLASS_ETHERNET) {
            continue;
        }
        if (dev->vendor_id != 0x8086U) {
            continue;
        }
        if (init_device(dev) == 0) {
            return 0;
        }
    }
    return -1;
}

int e1000_ready(void) {
    return nic_ready_flag;
}

void e1000_get_mac(uint8_t mac[6]) {
    for (int i = 0; i < 6; i++) {
        mac[i] = nic_mac[i];
    }
}

int e1000_send(const void *frame, size_t len) {
    if (!nic_ready_flag || frame == 0 || len == 0 || len > E1000_BUF_SIZE) {
        return -1;
    }
    const uint8_t *src = (const uint8_t *)frame;
    uint16_t index = tx_index;
    for (size_t i = 0; i < len; i++) {
        tx_buf_virt[index][i] = src[i];
    }
    size_t send_len = len;
    if (send_len < 60U) {
        for (size_t i = send_len; i < 60U; i++) {
            tx_buf_virt[index][i] = 0;
        }
        send_len = 60U;
    }

    tx_legacy[index].addr = tx_buf_phys[index];
    tx_legacy[index].length = (uint16_t)send_len;
    tx_legacy[index].cso = 0;
    tx_legacy[index].cmd = E1000_TXD_CMD_EOP | E1000_TXD_CMD_IFCS | E1000_TXD_CMD_RS;
    tx_legacy[index].status = 0;
    tx_legacy[index].css = 0;
    tx_legacy[index].special = 0;

    tx_index = (uint16_t)((tx_index + 1U) % E1000_DESC_COUNT);
    mmio_write32(E1000_REG_TDT, tx_index);

    for (uint32_t spin = 0; spin < 1000000U; spin++) {
        if ((tx_legacy[index].status & E1000_TXD_STAT_DD) != 0) {
            return 0;
        }
    }
    return 0;
}

int e1000_recv(void *frame, size_t cap, size_t *out_len) {
    if (!nic_ready_flag || frame == 0 || out_len == 0) {
        return -1;
    }
    uint16_t index = rx_index;
    uint16_t length = 0;
    if ((rx_legacy[index].status & E1000_RXD_STAT_DD) == 0) {
        return -1;
    }
    length = rx_legacy[index].length;
    if (length > cap) {
        length = (uint16_t)cap;
    }
    uint8_t *dst = (uint8_t *)frame;
    for (uint16_t i = 0; i < length; i++) {
        dst[i] = rx_buf_virt[index][i];
    }
    *out_len = length;

    rx_legacy[index].addr = rx_buf_phys[index];
    rx_legacy[index].status = 0;
    rx_legacy[index].length = 0;
    mmio_write32(E1000_REG_RDT, index);
    rx_index = (uint16_t)((rx_index + 1U) % E1000_DESC_COUNT);
    return 0;
}
