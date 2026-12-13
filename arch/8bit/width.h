#ifndef ARCH_8BIT_WIDTH_H
#define ARCH_8BIT_WIDTH_H

#include <stdint.h>
#include <stddef.h>

#define ARCH_VARIANT_NAME "8bit"
#define ARCH_VARIANT_LABEL "8-bit"
#define ARCH_VARIANT_PROFILE "byte-banked"
#define ARCH_WIDTH_BITS 8U
#define ARCH_WORD_BITS 8U
#define ARCH_ADDR_BITS 8U
#define ARCH_BUS_BYTES 1U
#define ARCH_ADDR_LIMIT 0xFFULL
#define ARCH_EXTENT_LIMIT 256ULL
#define ARCH_KERNEL_BASE 0x00000000ULL
#define ARCH_PAGE_SIZE 256U
#define ARCH_PORT_MASK 0xFFU
#define ARCH_ZERO_PAGE_LIMIT 0xFFU
#define ARCH_BANK_SHIFT 8U
#define ARCH_BYTE_MAX 0xFFU

typedef uint8_t arch_word_t;
typedef uint8_t arch_addr_t;
typedef uint8_t arch_reg_t;
typedef uint8_t arch_bank_t;
typedef uint16_t arch_port_t;

uint8_t variant_mask8(uint16_t value);
arch_word_t variant_word_narrow(uint16_t value);
uint8_t variant_reg_read8(arch_port_t port);
void variant_reg_write8(arch_port_t port, uint8_t value);
uint8_t variant_bus_read8(const uint8_t *window, arch_addr_t offset);
void variant_bus_write8(uint8_t *window, arch_addr_t offset, uint8_t value);
int variant_is_zero_page(uint16_t address);
uint8_t variant_zero_page_offset(uint16_t address);
arch_bank_t variant_bank_select(arch_bank_t bank);
uint8_t variant_bank_offset(arch_addr_t offset);
uint16_t variant_bank_compose(arch_bank_t bank, arch_addr_t offset);
uint8_t variant_add8_wrap(uint8_t left, uint8_t right);
uint8_t variant_add8_sat(uint8_t left, uint8_t right);
uint8_t variant_sub8_sat(uint8_t left, uint8_t right);
uint8_t variant_mul8_sat(uint8_t left, uint8_t right);
int variant_extent_ok(uint64_t base, uint64_t length);
int variant_self_test(void);

#endif
