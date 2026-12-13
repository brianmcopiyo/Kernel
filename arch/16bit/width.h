#ifndef ARCH_16BIT_WIDTH_H
#define ARCH_16BIT_WIDTH_H

#include <stdint.h>
#include <stddef.h>

#define ARCH_VARIANT_NAME "16bit"
#define ARCH_VARIANT_LABEL "16-bit"
#define ARCH_VARIANT_PROFILE "segmented"
#define ARCH_WIDTH_BITS 16U
#define ARCH_WORD_BITS 16U
#define ARCH_ADDR_BITS 16U
#define ARCH_SEGMENT_BITS 16U
#define ARCH_ADDR_LIMIT 0xFFFFULL
#define ARCH_EXTENT_LIMIT 65536ULL
#define ARCH_KERNEL_BASE 0x00000000ULL
#define ARCH_PAGE_SIZE 512U
#define ARCH_PORT_MASK 0xFFFFU
#define ARCH_OFFSET_MASK 0xFFFFU
#define ARCH_REAL_LIMIT 0xFFFFFU
#define ARCH_WORD_ALIGN_MASK 0xFFFEU
#define ARCH_PARA_ALIGN_MASK 0xFFF0U
#define ARCH_SEGMENT_SHIFT 4U

typedef uint16_t arch_word_t;
typedef uint16_t arch_addr_t;
typedef uint16_t arch_reg_t;
typedef uint16_t arch_port_t;
typedef uint16_t arch_segment_t;
typedef uint16_t arch_offset_t;
typedef uint32_t arch_linear_t;

uint16_t variant_mask16(uint32_t value);
uint16_t variant_port_read16(arch_port_t port);
void variant_port_write16(arch_port_t port, uint16_t value);
arch_offset_t variant_offset16(uint32_t value);
arch_offset_t variant_offset16_add(arch_offset_t base, arch_offset_t delta);
arch_offset_t variant_align16_up(arch_offset_t offset);
arch_offset_t variant_para_align16(arch_offset_t offset);
int variant_segment_fits(arch_segment_t segment, arch_offset_t offset);
arch_offset_t variant_offset16_add_sat(arch_offset_t base, arch_offset_t delta);
arch_linear_t variant_segment_address(arch_segment_t segment, arch_offset_t offset);
arch_linear_t variant_cs_ip(arch_segment_t cs, arch_offset_t ip);
arch_linear_t variant_ds_si(arch_segment_t ds, arch_offset_t si);
int variant_extent_ok(uint64_t base, uint64_t length);
int variant_self_test(void);

#endif
