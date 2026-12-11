#include "width.h"
#include "../variant.h"

static volatile uint64_t variant_probe;
static volatile uint64_t variant_descriptor_sample;

uint32_t variant_bridge_narrow(uint64_t value) {
    return (uint32_t)(value & ARCH_COMPAT_LIMIT);
}

uint64_t variant_bridge_widen(uint32_t value) {
    return (uint64_t)value;
}

arch_descriptor64_t variant_descriptor_bridge(arch_descriptor32_t descriptor, uint32_t high) {
    return variant_bridge_widen(descriptor) | (variant_bridge_widen(high) << 32);
}

arch_addr_t variant_address_bridge(uint32_t low, uint32_t high) {
    return variant_bridge_widen(low) | (variant_bridge_widen(high) << 32);
}

int variant_extent_ok(uint64_t base, uint64_t length) {
    uint64_t end;
    if (length == 0ULL) {
        return 0;
    }
    if (base + length < base) {
        return 0;
    }
    end = base + length;
    if (variant_bridge_narrow(base) != (uint32_t)(base & ARCH_COMPAT_LIMIT)) {
        return 0;
    }
    if (end < base) {
        return 0;
    }
    return 1;
}

void variant_boot_init(void) {
    variant_probe = variant_address_bridge(0x80000000U, 0xFFFFFFFFU);
    variant_descriptor_sample = variant_descriptor_bridge(0x00009A00U, 0x00000000U);
    (void)variant_extent_ok(ARCH_KERNEL_BASE, ARCH_PAGE_SIZE);
    (void)variant_descriptor_sample;
    (void)variant_probe;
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
