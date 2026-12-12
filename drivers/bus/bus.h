#ifndef DRIVERS_BUS_BUS_H
#define DRIVERS_BUS_BUS_H

#include <stdint.h>

struct bus_diag_info {
    uint64_t pci_devices;
    uint64_t pci_buses;
    uint32_t acpi_present;
    uint32_t acpi_tables;
    uint32_t scan_status;
};

void bus_diag_init(void);
void bus_diag_refresh(void);
void bus_diag_get(struct bus_diag_info *out);
uint64_t bus_diag_pci_count(void);
uint32_t bus_diag_acpi_present(void);
int bus_diag_self_test(void);

#endif
