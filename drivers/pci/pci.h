#ifndef DRIVERS_PCI_PCI_H
#define DRIVERS_PCI_PCI_H

#include <stddef.h>
#include <stdint.h>

#define PCI_MAX_DEVICES 64U
#define PCI_BAR_COUNT   6U

struct pci_device {
    uint8_t bus;
    uint8_t slot;
    uint8_t func;
    uint16_t vendor_id;
    uint16_t device_id;
    uint8_t class_code;
    uint8_t subclass_code;
    uint8_t prog_if;
    uint8_t header_type;
    uint8_t irq_line;
    uint32_t bar[PCI_BAR_COUNT];
};

void pci_init(void);
uint32_t pci_read_config32(uint8_t bus, uint8_t slot, uint8_t func, uint8_t offset);
uint16_t pci_read_config16(uint8_t bus, uint8_t slot, uint8_t func, uint8_t offset);
uint8_t pci_read_config8(uint8_t bus, uint8_t slot, uint8_t func, uint8_t offset);
void pci_write_config16(uint8_t bus, uint8_t slot, uint8_t func, uint8_t offset, uint16_t value);
size_t pci_get_device_count(void);
const struct pci_device *pci_get_device(size_t index);
int pci_find_by_class(uint8_t class_code, uint8_t subclass_code, size_t start_index, struct pci_device *out_dev, size_t *out_index);

#endif
