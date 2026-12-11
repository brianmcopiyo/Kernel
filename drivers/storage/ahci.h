#ifndef DRIVERS_STORAGE_AHCI_H
#define DRIVERS_STORAGE_AHCI_H

#include <stddef.h>
#include <stdint.h>

#define AHCI_MAX_PORTS 32U

struct ahci_port_info {
    uint32_t port_number;
    uint32_t signature;
    uint32_t ssts;
    int active;
};

int ahci_init(void);
size_t ahci_get_port_count(void);
const struct ahci_port_info *ahci_get_port_info(size_t index);
uint64_t ahci_get_abar_phys(void);
int ahci_read_sectors(uint32_t port_number, uint64_t lba, uint32_t count, void *buf);
int ahci_write_sectors(uint32_t port_number, uint64_t lba, uint32_t count, const void *buf);

#endif
