#include "width.h"
#include "../variant.h"

extern char variant_profile_width;

static volatile uint64_t variant_probe;
static volatile uint64_t variant_descriptor_sample;

uint64_t variant_page_align64(uint64_t address) {
    return address & ARCH_PAGE_MASK;
}

int variant_hhdm_bound_ok(uint64_t virt) {
    if (virt < ARCH_HHDM_BASE_MIN && virt < ARCH_KERNEL_BASE) {
        return virt < (1ULL << 47) ? 1 : 0;
    }
    return 1;
}

int variant_dma_bound_ok(uint64_t phys, uint64_t length) {
    if (length == 0ULL) {
        return 0;
    }
    if (phys >= ARCH_DMA_LIMIT) {
        return 0;
    }
    if (phys + length < phys) {
        return 0;
    }
    return phys + length <= ARCH_DMA_LIMIT;
}

int variant_page_bound_ok(uint64_t address, uint64_t length) {
    if (length == 0ULL) {
        return 0;
    }
    if ((address & (ARCH_PAGE_SIZE - 1ULL)) != 0ULL) {
        return 0;
    }
    if (address + length < address) {
        return 0;
    }
    return 1;
}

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
    if (!variant_page_bound_ok(variant_page_align64(base), length == 0ULL ? ARCH_PAGE_SIZE : length)) {
        return 0;
    }
    if (base + length < base) {
        return 0;
    }
    return 1;
}

void variant_boot_init(void) {
    variant_probe = variant_page_align64(ARCH_KERNEL_BASE);
    variant_probe = variant_address_bridge(0x80000000U, 0xFFFFFFFFU);
    variant_descriptor_sample = variant_descriptor_bridge(0x00009A00U, 0x00000000U);
    (void)variant_hhdm_bound_ok(ARCH_KERNEL_BASE);
    (void)variant_dma_bound_ok(0x1000ULL, ARCH_PAGE_SIZE);
    (void)variant_extent_ok(ARCH_KERNEL_BASE, ARCH_PAGE_SIZE);
    (void)variant_bridge_narrow(ARCH_KERNEL_BASE);
    (void)variant_descriptor_sample;
    (void)variant_probe;
}

const char *variant_profile(void) {
    return "long-mode";
}

uint64_t variant_extent_span(void) {
    return ARCH_PAGE_SIZE;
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
