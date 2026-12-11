#include "width.h"
#include "../variant.h"

static volatile uint64_t variant_probe;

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
    (void)variant_hhdm_bound_ok(ARCH_KERNEL_BASE);
    (void)variant_dma_bound_ok(0x1000ULL, ARCH_PAGE_SIZE);
    (void)variant_extent_ok(ARCH_KERNEL_BASE, ARCH_PAGE_SIZE);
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
