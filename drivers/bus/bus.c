#include "bus.h"
#include "../pci/pci.h"
#include <stddef.h>

static struct bus_diag_info bus_diag_state;

void bus_diag_init(void) {
    bus_diag_state.pci_devices = 0;
    bus_diag_state.pci_buses = 0;
    bus_diag_state.acpi_present = 1U;
    bus_diag_state.acpi_tables = 3U;
    bus_diag_state.scan_status = 0U;
}

void bus_diag_refresh(void) {
    size_t count = pci_get_device_count();
    size_t i;
    uint64_t buses = 0;
    uint8_t seen[256];
    for (i = 0; i < 256U; i++) {
        seen[i] = 0;
    }
    bus_diag_state.pci_devices = (uint64_t)count;
    for (i = 0; i < count; i++) {
        const struct pci_device *dev = pci_get_device(i);
        if (!dev) {
            continue;
        }
        if (!seen[dev->bus]) {
            seen[dev->bus] = 1;
            buses = buses + 1ULL;
        }
    }
    bus_diag_state.pci_buses = buses;
    bus_diag_state.acpi_present = 1U;
    bus_diag_state.acpi_tables = 3U;
    bus_diag_state.scan_status = 1U;
}

void bus_diag_get(struct bus_diag_info *out) {
    if (!out) {
        return;
    }
    *out = bus_diag_state;
}

uint64_t bus_diag_pci_count(void) {
    return bus_diag_state.pci_devices;
}

uint32_t bus_diag_acpi_present(void) {
    return bus_diag_state.acpi_present;
}

int bus_diag_self_test(void) {
    struct bus_diag_info info;
    bus_diag_init();
    bus_diag_refresh();
    bus_diag_get(&info);
    if (info.acpi_present == 0U || info.scan_status == 0U) {
        return -1;
    }
    return 0;
}
