#include "ahci.h"
#include "../../block/block.h"
#include "../../drivers/pci/pci.h"
#include "../../mm/pmm.h"
#include "../../mm/vmm.h"

#define PCI_CLASS_STORAGE      0x01U
#define PCI_SUBCLASS_SATA      0x06U
#define PCI_REG_COMMAND        0x04U
#define PCI_CMD_MEMORY_SPACE   0x0002U
#define PCI_CMD_BUS_MASTER     0x0004U
#define PCI_BAR5_INDEX         5U

#define HBA_REG_CAP            0x00U
#define HBA_REG_GHC            0x04U
#define HBA_REG_IS             0x08U
#define HBA_REG_PI             0x0CU
#define HBA_REG_VS             0x10U

#define GHC_AE                 (1UL << 31)

#define HBA_PORT_BASE          0x100U
#define HBA_PORT_STRIDE        0x80U
#define PORT_REG_CLB           0x00U
#define PORT_REG_CLBU          0x04U
#define PORT_REG_FB            0x08U
#define PORT_REG_FBU           0x0CU
#define PORT_REG_IS            0x10U
#define PORT_REG_IE            0x14U
#define PORT_REG_CMD           0x18U
#define PORT_REG_TFD           0x20U
#define PORT_REG_SIG           0x24U
#define PORT_REG_SSTS          0x28U
#define PORT_REG_SCTL          0x2CU
#define PORT_REG_SERR          0x30U
#define PORT_REG_CI            0x38U

#define PORT_CMD_ST            (1UL << 0)
#define PORT_CMD_FRE           (1UL << 4)
#define PORT_CMD_FR            (1UL << 14)
#define PORT_CMD_CR            (1UL << 15)

#define PORT_TFD_BSY           0x80U
#define PORT_TFD_DRQ           0x08U
#define PORT_TFD_ERR           0x01U

#define SSTS_DET_MASK          0x0FU
#define SSTS_DET_PRESENT       0x03U
#define SSTS_IPM_MASK          0x0F00U
#define SSTS_IPM_ACTIVE        0x0100U

#define SATA_SIG_ATA           0x00000101U
#define AHCI_MMIO_VIRT_BASE    0xFFFFFFFF90000000ULL
#define AHCI_MMIO_MAP_PAGES    2U

#define FIS_TYPE_REG_H2D       0x27U
#define ATA_CMD_READ_DMA_EX    0x25U
#define ATA_CMD_WRITE_DMA_EX   0x35U
#define AHCI_PRDT_MAX_BYTES    0x400000ULL
#define AHCI_CMD_SLOT          0U

struct __attribute__((packed)) ahci_cmd_header {
    uint16_t flags;
    uint16_t prdtl;
    uint32_t prdbc;
    uint32_t ctba;
    uint32_t ctbau;
    uint32_t reserved[4];
};

struct __attribute__((packed)) ahci_prdt_entry {
    uint32_t dba;
    uint32_t dbau;
    uint32_t reserved;
    uint32_t dbc_interrupt;
};

struct __attribute__((packed)) ahci_cmd_table {
    uint8_t cfis[64];
    uint8_t acmd[16];
    uint8_t reserved[48];
    struct ahci_prdt_entry prdt[1];
};

struct __attribute__((packed)) fis_reg_h2d {
    uint8_t fis_type;
    uint8_t pmport_c;
    uint8_t command;
    uint8_t feature_low;
    uint8_t lba0;
    uint8_t lba1;
    uint8_t lba2;
    uint8_t device;
    uint8_t lba3;
    uint8_t lba4;
    uint8_t lba5;
    uint8_t feature_high;
    uint8_t count_low;
    uint8_t count_high;
    uint8_t icc;
    uint8_t control;
    uint8_t reserved[4];
};

struct ahci_port_dma {
    uint32_t port_number;
    volatile struct ahci_cmd_header *cmd_list;
    uint64_t cmd_list_phys;
    volatile uint8_t *fis_base;
    uint64_t fis_phys;
    volatile struct ahci_cmd_table *cmd_table;
    uint64_t cmd_table_phys;
    int dma_ready;
};

static volatile uint8_t *abar_mmio = 0;
static uint64_t abar_phys_addr = 0;
static struct ahci_port_info detected_ports[AHCI_MAX_PORTS];
static size_t detected_port_count = 0;
static struct ahci_port_dma port_dma_state[AHCI_MAX_PORTS];

static inline uint32_t mmio_read32(uint32_t offset) {
    const volatile uint32_t *reg = (const volatile uint32_t *)(abar_mmio + offset);
    return *reg;
}

static inline void mmio_write32(uint32_t offset, uint32_t value) {
    volatile uint32_t *reg = (volatile uint32_t *)(abar_mmio + offset);
    *reg = value;
}

static inline uint32_t port_read32(uint32_t port, uint32_t reg_offset) {
    return mmio_read32(HBA_PORT_BASE + (port * HBA_PORT_STRIDE) + reg_offset);
}

static inline void port_write32(uint32_t port, uint32_t reg_offset, uint32_t value) {
    mmio_write32(HBA_PORT_BASE + (port * HBA_PORT_STRIDE) + reg_offset, value);
}

static void zero_bytes(volatile void *dst, size_t len) {
    volatile uint8_t *p = (volatile uint8_t *)dst;
    for (size_t i = 0; i < len; i++) {
        p[i] = 0;
    }
}

static void copy_bytes(void *dst, const void *src, size_t len) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    for (size_t i = 0; i < len; i++) {
        d[i] = s[i];
    }
}

static int map_abar_region(uint64_t phys_addr) {
    uint64_t *pml4 = vmm_get_kernel_pml4();
    if (pml4 == 0) {
        return -1;
    }

    uint64_t aligned_phys = phys_addr & ~0xFFFULL;
    for (uint64_t i = 0; i < AHCI_MMIO_MAP_PAGES; i++) {
        uint64_t page_phys = aligned_phys + (i * PAGE_SIZE);
        uint64_t page_virt = AHCI_MMIO_VIRT_BASE + (i * PAGE_SIZE);
        uint64_t flags = PTE_PRESENT | PTE_WRITABLE | PTE_CACHE_DISABLE | PTE_NO_EXECUTE;
        if (vmm_map_page(pml4, page_virt, page_phys, flags) != 0) {
            return -1;
        }
    }

    abar_mmio = (volatile uint8_t *)(uintptr_t)(AHCI_MMIO_VIRT_BASE + (phys_addr & 0xFFFULL));
    abar_phys_addr = phys_addr;
    return 0;
}

static void stop_port_cmd(uint32_t port) {
    uint32_t cmd = port_read32(port, PORT_REG_CMD);
    cmd &= (uint32_t)~(PORT_CMD_ST | PORT_CMD_FRE);
    port_write32(port, PORT_REG_CMD, cmd);

    for (uint32_t i = 0; i < 1000000U; i++) {
        uint32_t cur = port_read32(port, PORT_REG_CMD);
        if ((cur & (PORT_CMD_FR | PORT_CMD_CR)) == 0) {
            break;
        }
    }
}

static void start_port_cmd(uint32_t port) {
    for (uint32_t i = 0; i < 1000000U; i++) {
        if ((port_read32(port, PORT_REG_CMD) & PORT_CMD_CR) == 0) {
            break;
        }
    }

    uint32_t cmd = port_read32(port, PORT_REG_CMD);
    cmd |= PORT_CMD_FRE;
    port_write32(port, PORT_REG_CMD, cmd);
    cmd |= PORT_CMD_ST;
    port_write32(port, PORT_REG_CMD, cmd);
}

static int setup_port_dma(uint32_t port) {
    void *clb_phys = pmm_alloc_page();
    void *fis_phys = pmm_alloc_page();
    void *ct_phys = pmm_alloc_page();
    if (clb_phys == 0 || fis_phys == 0 || ct_phys == 0) {
        return -1;
    }

    volatile struct ahci_cmd_header *clb_virt =
        (volatile struct ahci_cmd_header *)vmm_phys_to_virt((uint64_t)(uintptr_t)clb_phys);
    volatile uint8_t *fis_virt =
        (volatile uint8_t *)vmm_phys_to_virt((uint64_t)(uintptr_t)fis_phys);
    volatile struct ahci_cmd_table *ct_virt =
        (volatile struct ahci_cmd_table *)vmm_phys_to_virt((uint64_t)(uintptr_t)ct_phys);

    zero_bytes(clb_virt, PAGE_SIZE);
    zero_bytes(fis_virt, PAGE_SIZE);
    zero_bytes(ct_virt, PAGE_SIZE);

    stop_port_cmd(port);

    uint64_t clb_addr = (uint64_t)(uintptr_t)clb_phys;
    uint64_t fis_addr = (uint64_t)(uintptr_t)fis_phys;
    uint64_t ct_addr = (uint64_t)(uintptr_t)ct_phys;

    port_write32(port, PORT_REG_CLB, (uint32_t)(clb_addr & 0xFFFFFFFFULL));
    port_write32(port, PORT_REG_CLBU, (uint32_t)((clb_addr >> 32) & 0xFFFFFFFFULL));
    port_write32(port, PORT_REG_FB, (uint32_t)(fis_addr & 0xFFFFFFFFULL));
    port_write32(port, PORT_REG_FBU, (uint32_t)((fis_addr >> 32) & 0xFFFFFFFFULL));

    clb_virt[AHCI_CMD_SLOT].ctba = (uint32_t)(ct_addr & 0xFFFFFFFFULL);
    clb_virt[AHCI_CMD_SLOT].ctbau = (uint32_t)((ct_addr >> 32) & 0xFFFFFFFFULL);
    clb_virt[AHCI_CMD_SLOT].prdtl = 1U;

    port_write32(port, PORT_REG_SERR, port_read32(port, PORT_REG_SERR));
    port_write32(port, PORT_REG_IS, 0xFFFFFFFFU);

    start_port_cmd(port);

    struct ahci_port_dma *dma = &port_dma_state[port];
    dma->port_number = port;
    dma->cmd_list = clb_virt;
    dma->cmd_list_phys = clb_addr;
    dma->fis_base = fis_virt;
    dma->fis_phys = fis_addr;
    dma->cmd_table = ct_virt;
    dma->cmd_table_phys = ct_addr;
    dma->dma_ready = 1;
    return 0;
}

static int ahci_dma_transfer(uint32_t port_number, uint64_t lba, uint32_t count, void *buf, int is_write) {
    if (abar_mmio == 0 || port_number >= AHCI_MAX_PORTS || buf == 0 || count == 0 || count > 65535U) {
        return -1;
    }

    struct ahci_port_dma *dma = &port_dma_state[port_number];
    if (!dma->dma_ready) {
        return -1;
    }

    size_t total_bytes = (size_t)count * (size_t)BLOCK_SECTOR_SIZE;
    if (total_bytes > AHCI_PRDT_MAX_BYTES) {
        return -1;
    }

    size_t dma_pages = (total_bytes + PAGE_SIZE - 1U) / PAGE_SIZE;
    void *dma_phys = pmm_alloc_pages(dma_pages);
    if (dma_phys == 0) {
        return -1;
    }

    void *dma_virt = vmm_phys_to_virt((uint64_t)(uintptr_t)dma_phys);
    if (is_write) {
        copy_bytes(dma_virt, buf, total_bytes);
    } else {
        zero_bytes(dma_virt, total_bytes);
    }

    for (uint32_t spin = 0; spin < 1000000U; spin++) {
        uint32_t tfd = port_read32(port_number, PORT_REG_TFD);
        if ((tfd & (PORT_TFD_BSY | PORT_TFD_DRQ)) == 0) {
            break;
        }
    }

    port_write32(port_number, PORT_REG_IS, 0xFFFFFFFFU);

    volatile struct ahci_cmd_header *hdr = &dma->cmd_list[AHCI_CMD_SLOT];
    uint16_t fis_dwords = (uint16_t)(sizeof(struct fis_reg_h2d) / sizeof(uint32_t));
    hdr->flags = (uint16_t)(fis_dwords | (is_write ? (1U << 6) : 0U));
    hdr->prdtl = 1U;
    hdr->prdbc = 0;

    volatile struct ahci_cmd_table *ct = dma->cmd_table;
    zero_bytes((void *)ct->cfis, sizeof(ct->cfis));
    zero_bytes((void *)ct->acmd, sizeof(ct->acmd));

    volatile struct fis_reg_h2d *fis = (volatile struct fis_reg_h2d *)ct->cfis;
    fis->fis_type = FIS_TYPE_REG_H2D;
    fis->pmport_c = 0x80U;
    fis->command = is_write ? ATA_CMD_WRITE_DMA_EX : ATA_CMD_READ_DMA_EX;
    fis->lba0 = (uint8_t)(lba & 0xFFU);
    fis->lba1 = (uint8_t)((lba >> 8) & 0xFFU);
    fis->lba2 = (uint8_t)((lba >> 16) & 0xFFU);
    fis->device = (1U << 6);
    fis->lba3 = (uint8_t)((lba >> 24) & 0xFFU);
    fis->lba4 = (uint8_t)((lba >> 32) & 0xFFU);
    fis->lba5 = (uint8_t)((lba >> 40) & 0xFFU);
    fis->count_low = (uint8_t)(count & 0xFFU);
    fis->count_high = (uint8_t)((count >> 8) & 0xFFU);
    fis->control = 0x08U;

    uint64_t buf_phys = (uint64_t)(uintptr_t)dma_phys;
    ct->prdt[0].dba = (uint32_t)(buf_phys & 0xFFFFFFFFULL);
    ct->prdt[0].dbau = (uint32_t)((buf_phys >> 32) & 0xFFFFFFFFULL);
    ct->prdt[0].reserved = 0;
    ct->prdt[0].dbc_interrupt = (uint32_t)((total_bytes - 1U) | (1UL << 31));

    port_write32(port_number, PORT_REG_CI, (1UL << AHCI_CMD_SLOT));

    int status = -1;
    for (uint32_t spin = 0; spin < 5000000U; spin++) {
        uint32_t ci = port_read32(port_number, PORT_REG_CI);
        uint32_t tfd = port_read32(port_number, PORT_REG_TFD);
        if ((tfd & PORT_TFD_ERR) != 0) {
            status = -1;
            break;
        }
        if ((ci & (1UL << AHCI_CMD_SLOT)) == 0) {
            status = 0;
            break;
        }
    }

    if (status == 0 && !is_write) {
        copy_bytes(buf, dma_virt, total_bytes);
    }

    pmm_free_pages(dma_phys, dma_pages);
    return status;
}

int ahci_read_sectors(uint32_t port_number, uint64_t lba, uint32_t count, void *buf) {
    return ahci_dma_transfer(port_number, lba, count, buf, 0);
}

int ahci_write_sectors(uint32_t port_number, uint64_t lba, uint32_t count, const void *buf) {
    return ahci_dma_transfer(port_number, lba, count, (void *)buf, 1);
}

static int block_ahci_read(void *ctx, uint64_t lba, uint32_t count, void *buf) {
    uint32_t port_number = (uint32_t)(uintptr_t)ctx;
    return ahci_read_sectors(port_number, lba, count, buf);
}

static int block_ahci_write(void *ctx, uint64_t lba, uint32_t count, const void *buf) {
    uint32_t port_number = (uint32_t)(uintptr_t)ctx;
    return ahci_write_sectors(port_number, lba, count, buf);
}

static void register_sata_block_device(uint32_t port_num) {
    struct block_device dev;
    dev.name[0] = 's';
    dev.name[1] = 'd';
    dev.name[2] = (char)('a' + (port_num % 26U));
    dev.name[3] = '\0';
    dev.sector_count = 0;
    dev.sector_size = BLOCK_SECTOR_SIZE;
    dev.read = block_ahci_read;
    dev.write = block_ahci_write;
    dev.ctx = (void *)(uintptr_t)port_num;
    (void)block_register(&dev);
}

int ahci_init(void) {
    detected_port_count = 0;
    for (uint32_t i = 0; i < AHCI_MAX_PORTS; i++) {
        port_dma_state[i].dma_ready = 0;
    }

    struct pci_device ahci_dev;
    if (pci_find_by_class(PCI_CLASS_STORAGE, PCI_SUBCLASS_SATA, 0, &ahci_dev, 0) != 0) {
        return -1;
    }

    uint16_t cmd = pci_read_config16(ahci_dev.bus, ahci_dev.slot, ahci_dev.func, PCI_REG_COMMAND);
    cmd = (uint16_t)(cmd | PCI_CMD_MEMORY_SPACE | PCI_CMD_BUS_MASTER);
    pci_write_config16(ahci_dev.bus, ahci_dev.slot, ahci_dev.func, PCI_REG_COMMAND, cmd);

    uint64_t bar5 = (uint64_t)(ahci_dev.bar[PCI_BAR5_INDEX] & ~0x0FUL);
    if (bar5 == 0) {
        return -1;
    }

    if (map_abar_region(bar5) != 0) {
        return -1;
    }

    uint32_t ghc = mmio_read32(HBA_REG_GHC);
    if ((ghc & GHC_AE) == 0) {
        mmio_write32(HBA_REG_GHC, ghc | GHC_AE);
    }

    uint32_t pi = mmio_read32(HBA_REG_PI);
    for (uint32_t port = 0; port < AHCI_MAX_PORTS; port++) {
        if ((pi & (1UL << port)) == 0) {
            continue;
        }

        uint32_t port_base = HBA_PORT_BASE + (port * HBA_PORT_STRIDE);
        uint32_t ssts = mmio_read32(port_base + PORT_REG_SSTS);
        uint32_t det = ssts & SSTS_DET_MASK;
        uint32_t ipm = ssts & SSTS_IPM_MASK;

        if (det == SSTS_DET_PRESENT && ipm == SSTS_IPM_ACTIVE) {
            uint32_t sig = mmio_read32(port_base + PORT_REG_SIG);
            if (detected_port_count < AHCI_MAX_PORTS) {
                struct ahci_port_info *info = &detected_ports[detected_port_count++];
                info->port_number = port;
                info->signature = sig;
                info->ssts = ssts;
                info->active = 1;
            }
            if (sig == SATA_SIG_ATA) {
                (void)setup_port_dma(port);
                register_sata_block_device(port);
            }
        }
    }

    return 0;
}

size_t ahci_get_port_count(void) {
    return detected_port_count;
}

const struct ahci_port_info *ahci_get_port_info(size_t index) {
    if (index >= detected_port_count) {
        return 0;
    }
    return &detected_ports[index];
}

uint64_t ahci_get_abar_phys(void) {
    return abar_phys_addr;
}
