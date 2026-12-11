#include "width.h"
#include "../variant.h"

extern char variant_profile_width;

static volatile uint64_t variant_probe;
static volatile uint64_t variant_descriptor_sample;

void variant_boot_init(void) {
    variant_probe = variant_address_bridge(0x80000000U, 0xFFFFFFFFU);
    variant_descriptor_sample = variant_descriptor_bridge(0x00009A00U, 0x00000000U);
    (void)variant_bridge_narrow_ok(ARCH_COMPAT_LIMIT);
    (void)variant_bridge_widen_ok(0x80000000U);
    (void)variant_compat_trunc_ok(ARCH_KERNEL_BASE);
    (void)variant_compat_bound_ok(0x1000ULL, ARCH_PAGE_SIZE);
    (void)variant_native_bound_ok(ARCH_KERNEL_BASE, ARCH_PAGE_SIZE);
    (void)variant_extent_ok(ARCH_KERNEL_BASE, ARCH_PAGE_SIZE);
    (void)variant_bridge_narrow(ARCH_COMPAT_LIMIT);
    (void)variant_descriptor_sample;
    (void)variant_probe;
    (void)ARCH_PAGE_MASK32;
}

const char *variant_name(void) {
    return ARCH_VARIANT_NAME;
}

const char *variant_label(void) {
    return ARCH_VARIANT_LABEL;
}

const char *variant_profile(void) {
    return ARCH_VARIANT_PROFILE;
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

uint64_t variant_extent_span(void) {
    return ARCH_PAGE_SIZE;
}

uint64_t variant_link_width(void) {
    return (uint64_t)(uintptr_t)&variant_profile_width;
}
