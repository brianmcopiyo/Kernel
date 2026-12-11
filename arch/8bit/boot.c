#include "width.h"
#include "../variant.h"
#include "../x86_64/io.h"

extern char variant_profile_width;

static volatile uint8_t variant_probe;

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

int variant_extent_ok(uint64_t base, uint64_t length) {
    if (length == 0ULL || length > ARCH_EXTENT_LIMIT) {
        return 0;
    }
    if (base > ARCH_ADDR_LIMIT) {
        return 0;
    }
    if (base + length < base) {
        return 0;
    }
    if (base + length - 1ULL > ARCH_ADDR_LIMIT) {
        return 0;
    }
    return 1;
}

void variant_boot_init(void) {
    variant_probe = variant_word_narrow(0x1A5U);
    (void)variant_extent_ok((uint64_t)variant_probe, 16ULL);
    (void)variant_mask8(variant_probe);
}

const char *variant_profile(void) {
    return "byte-banked";
}

uint64_t variant_extent_span(void) {
    return 16ULL;
}

uint64_t variant_link_width(void) {
    return (uint64_t)(uintptr_t)&variant_profile_width;
}

const char *variant_name(void) {
    return ARCH_VARIANT_NAME;
}

const char *variant_label(void) {
    return ARCH_VARIANT_LABEL;
}

unsigned int variant_width_bits(void) {
    return ARCH_WIDTH_BITS;
}

unsigned int variant_word_bits(void) {
    return ARCH_WORD_BITS;
}

unsigned int variant_addr_bits(void) {
    return ARCH_ADDR_BITS;
}

uint64_t variant_kernel_base(void) {
    return ARCH_KERNEL_BASE;
}
