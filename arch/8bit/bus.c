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

int variant_self_test(void) {
    uint8_t window[ARCH_PAGE_SIZE];
    uint8_t offset = variant_zero_page_offset(0x0140U);
    uint8_t banked = variant_bank_window(0x01U, offset);
    uint16_t composed = variant_bank_address(0x01U, offset);
    uint8_t wrapped = variant_byte_add_wrap(0xF0U, 0x20U);
    uint8_t saturated = variant_byte_add_sat(0x20U, 0x15U);
    uint8_t narrowed = variant_word_narrow(0x1A5U);
    variant_bus_write_byte(window, banked, saturated);
    if (window[banked] != 0x35U) {
        return -1;
    }
    if (variant_bus_read_byte(window, banked) != 0x35U) {
        return -1;
    }
    if (wrapped != 0x10U || narrowed != 0xA5U || composed != 0x0140U) {
        return -1;
    }
    if (!variant_zero_page_ok(0x80U) || variant_zero_page_offset(0x80U) != 0x80U) {
        return -1;
    }
    if (!variant_extent_ok(0x10ULL, 0x10ULL) || variant_extent_ok(0xF0ULL, 0x20ULL)) {
        return -1;
    }
    if (variant_byte_sub_wrap(0x10U, 0x20U) != 0xF0U) {
        return -1;
    }
    if (variant_mask8(0x1FFU) != 0xFFU) {
        return -1;
    }
    return 0;
}
