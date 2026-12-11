#include "width.h"
#include "../variant.h"
#include "../x86_64/gdt.h"

extern char variant_profile_width;

static volatile uint64_t variant_probe;
static volatile int variant_check_state = 0;

void variant_boot_init(void) {
    variant_probe = variant_page_align64(ARCH_KERNEL_BASE);
    (void)variant_canonical_addr_ok(ARCH_KERNEL_BASE);
    (void)variant_higher_half_ok(ARCH_KERNEL_BASE);
    (void)variant_kernel_base_ok(ARCH_KERNEL_BASE);
    (void)variant_hhdm_bound_ok(ARCH_HHDM_BASE_MIN);
    (void)variant_dma_bound_ok(0x1000ULL, ARCH_PAGE_SIZE);
    (void)variant_page_bound_ok(ARCH_KERNEL_BASE, ARCH_PAGE_SIZE);
    (void)variant_extent_ok(ARCH_KERNEL_BASE, ARCH_PAGE_SIZE);
    (void)variant_limine_entry();
    (void)variant_probe;
    variant_check_state = (variant_self_test() == 0 && x86_64_machine_support_ready()) ? 1 : 0;
}

int variant_self_check_ok(void) {
    return variant_check_state;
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
