#ifndef ARCH_32BIT_WIDTH_H
#define ARCH_32BIT_WIDTH_H

#include <stdint.h>
#include <stddef.h>

#define ARCH_VARIANT_NAME "32bit"
#define ARCH_VARIANT_LABEL "32-bit"
#define ARCH_WIDTH_BITS 32U
#define ARCH_WORD_BITS 32U
#define ARCH_ADDR_BITS 32U
#define ARCH_ADDR_LIMIT 0xFFFFFFFFULL
#define ARCH_EXTENT_LIMIT 0xFFFFFFFFULL
#define ARCH_KERNEL_BASE 0xC0000000ULL
#define ARCH_PAGE_SIZE 4096U
#define ARCH_PAGE_MASK 0xFFFFF000U
#define ARCH_DESCRIPTOR_PRESENT 0x1U

typedef uint32_t arch_word_t;
typedef uint32_t arch_addr_t;
typedef uint32_t arch_reg_t;
typedef uint32_t arch_page_t;
typedef uint32_t arch_descriptor_t;

uint32_t variant_mask32(uint64_t value);
arch_page_t variant_page_index(arch_addr_t address);
arch_addr_t variant_page_align(arch_addr_t address);
arch_descriptor_t variant_descriptor_pack(arch_addr_t base, uint32_t limit, uint32_t flags);
int variant_extent_ok(uint64_t base, uint64_t length);

#endif
