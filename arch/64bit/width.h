#ifndef ARCH_64BIT_WIDTH_H
#define ARCH_64BIT_WIDTH_H

#include <stdint.h>
#include <stddef.h>

#define ARCH_VARIANT_NAME "64bit"
#define ARCH_VARIANT_LABEL "64-bit"
#define ARCH_VARIANT_PROFILE "long-mode"
#define ARCH_WIDTH_BITS 64U
#define ARCH_WORD_BITS 64U
#define ARCH_ADDR_BITS 64U
#define ARCH_KERNEL_BASE 0xffffffff80000000ULL
#define ARCH_PAGE_SIZE 4096ULL
#define ARCH_DMA_LIMIT 0x1000000ULL
#define ARCH_HHDM_BASE_MIN 0xffff800000000000ULL
#define ARCH_PAGE_MASK 0xFFFFFFFFFFFFF000ULL
#define ARCH_CANONICAL_HIGH 0xFFFFULL
#define ARCH_CANONICAL_SIGN 47U

typedef uint64_t arch_word_t;
typedef uint64_t arch_addr_t;
typedef uint64_t arch_reg_t;
typedef uint64_t arch_page_t;

uint64_t variant_page_align64(uint64_t address);
int variant_canonical_addr_ok(uint64_t address);
int variant_higher_half_ok(uint64_t address);
int variant_kernel_base_ok(uint64_t address);
int variant_hhdm_bound_ok(uint64_t virt);
int variant_dma_bound_ok(uint64_t phys, uint64_t length);
int variant_page_bound_ok(uint64_t address, uint64_t length);
const char *variant_limine_entry(void);
int variant_extent_ok(uint64_t base, uint64_t length);
int variant_self_test(void);

#endif
