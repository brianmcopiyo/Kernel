#include "ahci.h"
#include "../../block/block.h"
#include "../../drivers/pci/pci.h"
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
#define PORT_REG_SIG           0x24U
#define PORT_REG_SSTS          0x28U

#define SSTS_DET_MASK          0x0FU
#define SSTS_DET_PRESENT       0x03U
#define SSTS_IPM_MASK          0x0F00U
#define SSTS_IPM_ACTIVE        0x0100U

#define SATA_SIG_ATA           0x00000101U
#define AHCI_MMIO_VIRT_BASE    0xFFFFFFFF90000000ULL
#define AHCI_MMIO_MAP_PAGES    2U

static volatile uint8_t *abar_mmio = 0;
static uint64_t abar_phys_addr = 0;
static struct ahci_port_info detected_ports[AHCI_MAX_PORTS];
static size_t detected_port_count = 0;

static inline uint32_t mmio_read32(uint32_t offset) {
    const volatile uint32_t *reg = (const volatile uint32_t *)(abar_mmio + offset);
    return *reg;
}

static inline void mmio_write32(uint32_t offset, uint32_t value) {
    volatile uint32_t *reg = (volatile uint32_t *)(abar_mmio + offset);
    *reg = value;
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

static void register_sata_block_device(uint32_t port_num) {
    struct block_device dev;
    dev.name[0] = 's';
    dev.name[1] = 'd';
    dev.name[2] = (char)('a' + (port_num % 26U));
    dev.name[3] = '\0';
    dev.sector_count = 0;
    dev.sector_size = BLOCK_SECTOR_SIZE;
    dev.read = 0;
    dev.write = 0;
    dev.ctx = 0;
    (void)block_register(&dev);
}

int ahci_init(void) {
    detected_port_count = 0;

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
