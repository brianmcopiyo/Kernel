#ifndef ARCH_VARIANT_H
#define ARCH_VARIANT_H

#include <stddef.h>
#include <stdint.h>

void variant_boot_init(void);
const char *variant_name(void);
const char *variant_label(void);
const char *variant_profile(void);
unsigned int variant_width_bits(void);
unsigned int variant_word_bits(void);
unsigned int variant_addr_bits(void);
uint64_t variant_kernel_base(void);
uint64_t variant_extent_span(void);
uint64_t variant_link_width(void);
int variant_extent_ok(uint64_t base, uint64_t length);
int variant_self_test(void);
int variant_self_check_ok(void);
uint64_t variant_page_align64(uint64_t address);
int variant_canonical_addr_ok(uint64_t address);
int variant_higher_half_ok(uint64_t address);
int variant_kernel_base_ok(uint64_t address);
int variant_hhdm_bound_ok(uint64_t virt);
int variant_dma_bound_ok(uint64_t phys, uint64_t length);
int variant_page_bound_ok(uint64_t address, uint64_t length);

#endif
