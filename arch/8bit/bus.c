#include "width.h"

static uint8_t port_inb8(uint16_t port) {
    uint8_t value;
    __asm__ volatile("inb %1, %0" : "=a"(value) : "Nd"(port) : "memory");
    return value;
}

static void port_outb8(uint16_t port, uint8_t value) {
    __asm__ volatile("outb %0, %1" : : "a"(value), "Nd"(port) : "memory");
}

uint8_t variant_mask8(uint16_t value) {
    return (uint8_t)(value & ARCH_PORT_MASK);
}

arch_word_t variant_word_narrow(uint16_t value) {
    return (arch_word_t)variant_mask8(value);
}

uint8_t variant_reg_read8(arch_port_t port) {
    return variant_mask8(port_inb8((uint16_t)port));
}

void variant_reg_write8(arch_port_t port, uint8_t value) {
    port_outb8((uint16_t)port, variant_mask8(value));
}

uint8_t variant_bus_read8(const uint8_t *window, arch_addr_t offset) {
    if (window == 0) {
        return 0;
    }
    return window[variant_bank_offset(offset)];
}

void variant_bus_write8(uint8_t *window, arch_addr_t offset, uint8_t value) {
    if (window == 0) {
        return;
    }
    window[variant_bank_offset(offset)] = variant_mask8(value);
}

int variant_is_zero_page(uint16_t address) {
    return address <= ARCH_ZERO_PAGE_LIMIT ? 1 : 0;
}

uint8_t variant_zero_page_offset(uint16_t address) {
    return (uint8_t)(address & ARCH_ZERO_PAGE_LIMIT);
}

arch_bank_t variant_bank_select(arch_bank_t bank) {
    return (arch_bank_t)variant_mask8((uint16_t)bank);
}

uint8_t variant_bank_offset(arch_addr_t offset) {
    return (uint8_t)(offset & ARCH_ZERO_PAGE_LIMIT);
}

uint16_t variant_bank_compose(arch_bank_t bank, arch_addr_t offset) {
    return (uint16_t)(((uint16_t)variant_bank_select(bank) << ARCH_BANK_SHIFT) |
                      (uint16_t)variant_bank_offset(offset));
}

uint8_t variant_add8_wrap(uint8_t left, uint8_t right) {
    return (uint8_t)((uint16_t)left + (uint16_t)right);
}

uint8_t variant_add8_sat(uint8_t left, uint8_t right) {
    uint16_t sum = (uint16_t)left + (uint16_t)right;
    if (sum > ARCH_BYTE_MAX) {
        return (uint8_t)ARCH_BYTE_MAX;
    }
    return (uint8_t)sum;
}

uint8_t variant_sub8_sat(uint8_t left, uint8_t right) {
    if (left < right) {
        return 0;
    }
    return (uint8_t)(left - right);
}

uint8_t variant_mul8_sat(uint8_t left, uint8_t right) {
    uint16_t prod = (uint16_t)left * (uint16_t)right;
    if (prod > ARCH_BYTE_MAX) {
        return (uint8_t)ARCH_BYTE_MAX;
    }
    return (uint8_t)prod;
}

int variant_self_test(void) {
    uint8_t window[ARCH_PAGE_SIZE];
    uint8_t offset = variant_zero_page_offset(0x0140U);
    arch_bank_t bank = variant_bank_select(0x01U);
    uint8_t banked = variant_bank_offset(offset);
    uint16_t composed = variant_bank_compose(bank, offset);
    uint8_t wrapped = variant_add8_wrap(0xF0U, 0x20U);
    uint8_t saturated = variant_add8_sat(0xF0U, 0x20U);
    uint8_t narrowed = variant_word_narrow(0x1A5U);
    variant_bus_write8(window, banked, saturated);
    if (window[banked] != 0xFFU) {
        return -1;
    }
    if (variant_bus_read8(window, banked) != 0xFFU) {
        return -1;
    }
    if (wrapped != 0x10U || narrowed != 0xA5U || composed != 0x0140U) {
        return -1;
    }
    if (!variant_is_zero_page(0x80U) || variant_zero_page_offset(0x80U) != 0x80U) {
        return -1;
    }
    if (!variant_extent_ok(0x10ULL, 0x10ULL) || variant_extent_ok(0xF0ULL, 0x20ULL)) {
        return -1;
    }
    if (variant_mask8(0x1FFU) != 0xFFU) {
        return -1;
    }
    if (variant_add8_sat(0x20U, 0x15U) != 0x35U) {
        return -1;
    }
    if (variant_sub8_sat(0x10U, 0x20U) != 0U || variant_sub8_sat(0x20U, 0x10U) != 0x10U) {
        return -1;
    }
    if (variant_mul8_sat(0x10U, 0x10U) != 0xFFU || variant_mul8_sat(0x04U, 0x05U) != 0x14U) {
        return -1;
    }
    return 0;
}
