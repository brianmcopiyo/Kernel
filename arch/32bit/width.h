#ifndef ARCH_32BIT_WIDTH_H
#define ARCH_32BIT_WIDTH_H

#include <stdint.h>
#include <stddef.h>

#define ARCH_VARIANT_NAME "32bit"
#define ARCH_VARIANT_LABEL "32-bit"
#define ARCH_VARIANT_PROFILE "protected"
#define ARCH_WIDTH_BITS 32U
#define ARCH_WORD_BITS 32U
#define ARCH_ADDR_BITS 32U
#define ARCH_ADDR_LIMIT 0xFFFFFFFFULL
#define ARCH_EXTENT_LIMIT 0xFFFFFFFFULL
#define ARCH_KERNEL_BASE 0xC0000000ULL
#define ARCH_PAGE_SIZE 4096U
#define ARCH_PAGE_MASK 0xFFFFF000U
#define ARCH_PAGE_OFFSET_MASK 0x00000FFFU
#define ARCH_PAGE_INDEX_MASK 0x000003FFU
#define ARCH_PAGE_DIR_SHIFT 22U
#define ARCH_PAGE_TABLE_SHIFT 12U
#define ARCH_DESCRIPTOR_PRESENT 0x1U

typedef uint32_t arch_word_t;
typedef uint32_t arch_addr_t;
typedef uint32_t arch_reg_t;
typedef uint32_t arch_page_t;
typedef uint64_t arch_descriptor_t;
typedef uint16_t arch_port_t;

uint32_t variant_mask32(uint64_t value);
arch_reg_t variant_reg_load32(arch_reg_t value);
arch_reg_t variant_reg_store32(arch_reg_t value);
uint32_t variant_port_read32(arch_port_t port);
void variant_port_write32(arch_port_t port, uint32_t value);
arch_page_t variant_page_index(arch_addr_t address);
arch_page_t variant_page_dir_index(arch_addr_t address);
arch_page_t variant_page_table_index(arch_addr_t address);
arch_page_t variant_page_offset32(arch_addr_t address);
arch_addr_t variant_page_align(arch_addr_t address);
int variant_span32_ok(uint32_t base, uint32_t length);
int variant_mul32_ok(uint32_t left, uint32_t right, uint32_t *out);
arch_descriptor_t variant_descriptor_pack(arch_addr_t base, uint32_t limit, uint32_t access, uint32_t flags);
arch_descriptor_t variant_gate_pack(arch_addr_t offset, uint32_t selector, uint32_t access);
int variant_extent_ok(uint64_t base, uint64_t length);
int variant_self_test(void);

#endif
