#include "internal.h"

void print_hex_byte(uint8_t byte) {
    static const char hex_chars[] = "0123456789ABCDEF";
    shell_emit_putc(hex_chars[(byte >> 4) & 0x0FU]);
    shell_emit_putc(hex_chars[byte & 0x0FU]);
}

int print_pci_devices(void) {
    size_t count = pci_get_device_count();
    shell_emit_flag_puts("PCI devices: ");
    shell_emit_put_dec(count);
    shell_emit_puts("\n");
    for (size_t i = 0; i < count; i++) {
        const struct pci_device *dev = pci_get_device(i);
        if (dev == 0) {
            continue;
        }
        shell_emit_put_dec(dev->bus);
        shell_emit_flag_puts(":");
        shell_emit_put_dec(dev->slot);
        shell_emit_flag_puts(".");
        shell_emit_put_dec(dev->func);
        shell_emit_puts(" ");
        shell_emit_put_hex16(dev->vendor_id);
        shell_emit_flag_puts(":");
        shell_emit_put_hex16(dev->device_id);
        shell_emit_flag_puts(" class=");
        shell_emit_put_dec(dev->class_code);
        shell_emit_flag_puts("/");
        shell_emit_put_dec(dev->subclass_code);
        shell_emit_puts("\n");
    }
    return 0;
}

int print_disks(void) {
    size_t ahci_ports = ahci_get_port_count();
    size_t block_count = block_get_count();
    shell_emit_flag_puts("AHCI active ports: ");
    shell_emit_put_dec(ahci_ports);
    shell_emit_flag_puts(" Block devices: ");
    shell_emit_put_dec(block_count);
    shell_emit_puts("\n");

    for (size_t i = 0; i < block_count; i++) {
        const struct block_device *dev = block_get_device(i);
        if (dev == 0) {
            continue;
        }
        shell_emit_puts("  ");
        shell_emit_puts(dev->name);
        shell_emit_flag_puts(" sector_size=");
        shell_emit_put_dec(dev->sector_size);
        shell_emit_puts("\n");
    }
    return 0;
}

int run_readtest(void) {
    if (block_get_count() == 0) {
        shell_emit_puts("No block device available.\n");
        return -1;
    }

    uint8_t sector[BLOCK_SECTOR_SIZE];
    for (size_t i = 0; i < BLOCK_SECTOR_SIZE; i++) {
        sector[i] = 0;
    }

    if (block_read_sectors(0, 0, 1, sector) != 0) {
        shell_emit_puts("Sector 0 read failed.\n");
        return -1;
    }

    const struct block_device *dev = block_get_device(0);
    shell_emit_puts(dev->name);
    shell_emit_flag_puts(" sector 0:");
    for (size_t i = 0; i < 16U; i++) {
        shell_emit_putc(' ');
        print_hex_byte(sector[i]);
    }
    shell_emit_puts("\n");
    return 0;
}
