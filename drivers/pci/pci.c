#include "pci.h"
#include "../../arch/x86_64/io.h"

#define PCI_CONFIG_ADDR_PORT 0x0CF8U
#define PCI_CONFIG_DATA_PORT 0x0CFCU
#define PCI_VENDOR_INVALID   0xFFFFU

static struct pci_device pci_devices[PCI_MAX_DEVICES];
static size_t pci_device_count = 0;

static uint32_t make_config_address(uint8_t bus, uint8_t slot, uint8_t func, uint8_t offset) {
    return (1UL << 31) |
           ((uint32_t)bus << 16) |
           ((uint32_t)(slot & 0x1FU) << 11) |
           ((uint32_t)(func & 0x07U) << 8) |
           ((uint32_t)(offset & 0xFCU));
}

uint32_t pci_read_config32(uint8_t bus, uint8_t slot, uint8_t func, uint8_t offset) {
    port_outl(PCI_CONFIG_ADDR_PORT, make_config_address(bus, slot, func, offset));
    return port_inl(PCI_CONFIG_DATA_PORT);
}

uint16_t pci_read_config16(uint8_t bus, uint8_t slot, uint8_t func, uint8_t offset) {
    uint32_t value = pci_read_config32(bus, slot, func, offset);
    return (uint16_t)((value >> ((offset & 2U) * 8U)) & 0xFFFFU);
}

uint8_t pci_read_config8(uint8_t bus, uint8_t slot, uint8_t func, uint8_t offset) {
    uint32_t value = pci_read_config32(bus, slot, func, offset);
    return (uint8_t)((value >> ((offset & 3U) * 8U)) & 0xFFU);
}

void pci_write_config16(uint8_t bus, uint8_t slot, uint8_t func, uint8_t offset, uint16_t value) {
    uint32_t current = pci_read_config32(bus, slot, func, offset);
    uint32_t shift = (uint32_t)((offset & 2U) * 8U);
    uint32_t mask = ~(0xFFFFUL << shift);
    uint32_t updated = (current & mask) | ((uint32_t)value << shift);
    port_outl(PCI_CONFIG_ADDR_PORT, make_config_address(bus, slot, func, offset));
    port_outl(PCI_CONFIG_DATA_PORT, updated);
}

static void scan_function(uint8_t bus, uint8_t slot, uint8_t func) {
    if (pci_device_count >= PCI_MAX_DEVICES) {
        return;
    }

    uint16_t vendor_id = pci_read_config16(bus, slot, func, 0x00U);
    if (vendor_id == PCI_VENDOR_INVALID) {
        return;
    }

    struct pci_device *dev = &pci_devices[pci_device_count++];
    dev->bus = bus;
    dev->slot = slot;
    dev->func = func;
    dev->vendor_id = vendor_id;
    dev->device_id = pci_read_config16(bus, slot, func, 0x02U);
    dev->header_type = pci_read_config8(bus, slot, func, 0x0EU);
    dev->prog_if = pci_read_config8(bus, slot, func, 0x09U);
    dev->subclass_code = pci_read_config8(bus, slot, func, 0x0AU);
    dev->class_code = pci_read_config8(bus, slot, func, 0x0BU);
    dev->irq_line = pci_read_config8(bus, slot, func, 0x3CU);

    for (uint8_t i = 0; i < PCI_BAR_COUNT; i++) {
        dev->bar[i] = pci_read_config32(bus, slot, func, (uint8_t)(0x10U + (i * 4U)));
    }
}

static void scan_slot(uint8_t bus, uint8_t slot) {
    uint16_t vendor_id = pci_read_config16(bus, slot, 0x00U, 0x00U);
    if (vendor_id == PCI_VENDOR_INVALID) {
        return;
    }

    scan_function(bus, slot, 0x00U);

    uint8_t header_type = pci_read_config8(bus, slot, 0x00U, 0x0EU);
    if ((header_type & 0x80U) != 0) {
        for (uint8_t func = 1U; func < 8U; func++) {
            scan_function(bus, slot, func);
        }
    }
}

void pci_init(void) {
    pci_device_count = 0;
    for (uint16_t bus = 0; bus < 256U; bus++) {
        for (uint8_t slot = 0; slot < 32U; slot++) {
            scan_slot((uint8_t)bus, slot);
        }
    }
}

size_t pci_get_device_count(void) {
    return pci_device_count;
}

const struct pci_device *pci_get_device(size_t index) {
    if (index >= pci_device_count) {
        return 0;
    }
    return &pci_devices[index];
}

int pci_find_by_class(uint8_t class_code, uint8_t subclass_code, size_t start_index, struct pci_device *out_dev, size_t *out_index) {
    for (size_t i = start_index; i < pci_device_count; i++) {
        if (pci_devices[i].class_code == class_code && pci_devices[i].subclass_code == subclass_code) {
            if (out_dev != 0) {
                *out_dev = pci_devices[i];
            }
            if (out_index != 0) {
                *out_index = i;
            }
            return 0;
        }
    }
    return -1;
}
