#ifndef ARCH_VARIANT_H
#define ARCH_VARIANT_H

#include <stdint.h>

void variant_boot_init(void);
const char *variant_name(void);
const char *variant_label(void);
unsigned int variant_width_bits(void);
unsigned int variant_word_bits(void);
unsigned int variant_addr_bits(void);
uint64_t variant_kernel_base(void);
int variant_extent_ok(uint64_t base, uint64_t length);

#endif
