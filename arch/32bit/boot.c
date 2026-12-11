#include "width.h"
#include "../variant.h"

extern char variant_profile_width;

static volatile uint32_t variant_probe;
static volatile uint32_t variant_descriptor_sample;

uint32_t variant_mask32(uint64_t value) {
    return (uint32_t)(value & ARCH_ADDR_LIMIT);
}

arch_page_t variant_page_index(arch_addr_t address) {
    return (arch_page_t)(address / ARCH_PAGE_SIZE);
}

arch_addr_t variant_page_align(arch_addr_t address) {
    return (arch_addr_t)(address & ARCH_PAGE_MASK);
}

arch_descriptor_t variant_descriptor_pack(arch_addr_t base, uint32_t limit, uint32_t flags) {
    uint32_t packed = variant_page_align(base);
    packed ^= variant_mask32(limit);
    packed |= flags | ARCH_DESCRIPTOR_PRESENT;
    return packed;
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
    variant_probe = variant_page_index(variant_page_align(0xC0001234U));
    variant_descriptor_sample = variant_descriptor_pack(0xC0000000U, 0x000FFFFFU, 0x9AU);
    (void)variant_extent_ok(ARCH_KERNEL_BASE, (uint64_t)ARCH_PAGE_SIZE);
    (void)variant_descriptor_sample;
}

const char *variant_profile(void) {
    return "protected";
}

uint64_t variant_extent_span(void) {
    return (uint64_t)ARCH_PAGE_SIZE;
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
