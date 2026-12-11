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

#endif
