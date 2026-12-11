#include "width.h"

uint64_t variant_page_align64(uint64_t address) {
    return address & ARCH_PAGE_MASK;
}

int variant_canonical_addr_ok(uint64_t address) {
    uint64_t high = address >> 48;
    if (((address >> ARCH_CANONICAL_SIGN) & 1ULL) != 0ULL) {
        return high == ARCH_CANONICAL_HIGH ? 1 : 0;
    }
    return high == 0ULL ? 1 : 0;
}

int variant_higher_half_ok(uint64_t address) {
    return variant_canonical_addr_ok(address) && address >= ARCH_HHDM_BASE_MIN ? 1 : 0;
}

int variant_kernel_base_ok(uint64_t address) {
    return variant_canonical_addr_ok(address) && address >= ARCH_KERNEL_BASE ? 1 : 0;
}

int variant_hhdm_bound_ok(uint64_t virt) {
    if (!variant_canonical_addr_ok(virt)) {
        return 0;
    }
    return virt >= ARCH_HHDM_BASE_MIN ? 1 : 0;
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
    return phys + length <= ARCH_DMA_LIMIT ? 1 : 0;
}

int variant_page_bound_ok(uint64_t address, uint64_t length) {
    if (length == 0ULL) {
        return 0;
    }
    if ((address & (ARCH_PAGE_SIZE - 1ULL)) != 0ULL) {
        return 0;
    }
    if (!variant_canonical_addr_ok(address)) {
        return 0;
    }
    if (address + length < address) {
        return 0;
    }
    return variant_canonical_addr_ok(address + length - 1ULL);
}

const char *variant_limine_entry(void) {
    return "kmain";
}

int variant_extent_ok(uint64_t base, uint64_t length) {
    if (length == 0ULL) {
        return 0;
    }
    if (base + length < base) {
        return 0;
    }
    if (!variant_canonical_addr_ok(base)) {
        return 0;
    }
    return variant_canonical_addr_ok(base + length - 1ULL);
}

int variant_self_test(void) {
    if (!variant_kernel_base_ok(ARCH_KERNEL_BASE)) {
        return -1;
    }
    if (!variant_hhdm_bound_ok(ARCH_HHDM_BASE_MIN + 0x100000ULL)) {
        return -1;
    }
    if (!variant_dma_bound_ok(0x10000ULL, 0x4000ULL) || variant_dma_bound_ok(0xFF0000ULL, 0x20000ULL)) {
        return -1;
    }
    if (variant_page_align64(ARCH_KERNEL_BASE) != ARCH_KERNEL_BASE) {
        return -1;
    }
    if (!variant_page_bound_ok(ARCH_KERNEL_BASE, ARCH_PAGE_SIZE)) {
        return -1;
    }
    if (!variant_canonical_addr_ok(ARCH_KERNEL_BASE) || !variant_higher_half_ok(ARCH_KERNEL_BASE)) {
        return -1;
    }
    if (!variant_extent_ok(ARCH_KERNEL_BASE, ARCH_PAGE_SIZE)) {
        return -1;
    }
    if (variant_limine_entry() == 0 || variant_limine_entry()[0] != 'k') {
        return -1;
    }
    return 0;
}
