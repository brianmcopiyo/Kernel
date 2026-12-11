#include "width.h"
#include "../x86_64/io.h"

uint8_t variant_mask8(uint16_t value) {
    return (uint8_t)(value & ARCH_PORT_MASK);
}

uint8_t variant_reg_read8(arch_port_t port) {
    return variant_mask8(port_inb((uint16_t)port));
}

void variant_reg_write8(arch_port_t port, uint8_t value) {
    port_outb((uint16_t)port, variant_mask8(value));
}

arch_word_t variant_word_narrow(uint16_t value) {
    return (arch_word_t)variant_mask8(value);
}

uint8_t variant_byte_add_wrap(uint8_t left, uint8_t right) {
    return (uint8_t)((uint16_t)left + (uint16_t)right);
}

uint8_t variant_byte_add_sat(uint8_t left, uint8_t right) {
    uint16_t sum = (uint16_t)left + (uint16_t)right;
    if (sum > ARCH_BYTE_MAX) {
        return (uint8_t)ARCH_BYTE_MAX;
    }
    return (uint8_t)sum;
}

uint8_t variant_byte_sub_wrap(uint8_t left, uint8_t right) {
    return (uint8_t)((uint16_t)left - (uint16_t)right);
}

uint8_t variant_zero_page_offset(uint16_t address) {
    return (uint8_t)(address & ARCH_ZERO_PAGE_LIMIT);
}

int variant_zero_page_ok(uint16_t address) {
    return address <= ARCH_ZERO_PAGE_LIMIT ? 1 : 0;
}

uint8_t variant_bank_window(arch_bank_t bank, arch_addr_t offset) {
    (void)bank;
    return offset;
}

uint16_t variant_bank_address(arch_bank_t bank, arch_addr_t offset) {
    return (uint16_t)(((uint16_t)bank << ARCH_BANK_SHIFT) | (uint16_t)offset);
}

uint8_t variant_bus_read_byte(const uint8_t *window, arch_addr_t offset) {
    if (window == 0) {
        return 0;
    }
    return window[offset];
}

void variant_bus_write_byte(uint8_t *window, arch_addr_t offset, uint8_t value) {
    if (window == 0) {
        return;
    }
    window[offset] = variant_mask8(value);
}
