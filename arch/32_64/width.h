#ifndef ARCH_32_64_WIDTH_H
#define ARCH_32_64_WIDTH_H

#include <stdint.h>
#include <stddef.h>

#define ARCH_VARIANT_NAME "32_64"
#define ARCH_VARIANT_LABEL "32_64"
#define ARCH_VARIANT_PROFILE "compat-bridge"
#define ARCH_WIDTH_BITS 64U
#define ARCH_WORD_BITS 32U
#define ARCH_ADDR_BITS 64U
#define ARCH_COMPAT_BITS 32U
#define ARCH_NATIVE_BITS 64U
#define ARCH_KERNEL_BASE 0xffffffff80000000ULL
#define ARCH_PAGE_SIZE 4096ULL
#define ARCH_COMPAT_LIMIT 0xFFFFFFFFULL
#define ARCH_PAGE_MASK32 0xFFFFF000U
#define ARCH_CANONICAL_HIGH 0xFFFFULL
#define ARCH_CANONICAL_SIGN 47U

typedef uint32_t arch_word_t;
typedef uint64_t arch_addr_t;
typedef uint32_t arch_reg32_t;
typedef uint64_t arch_reg64_t;
typedef uint32_t arch_descriptor32_t;
typedef uint64_t arch_descriptor64_t;

int variant_bridge_narrow_ok(uint64_t value);
uint32_t variant_bridge_narrow(uint64_t value);
uint64_t variant_bridge_widen(uint32_t value);
int variant_bridge_widen_ok(uint32_t value);
int variant_compat_trunc_ok(uint64_t native);
arch_descriptor64_t variant_descriptor_bridge(arch_descriptor32_t descriptor, uint32_t high);
arch_addr_t variant_address_bridge(uint32_t low, uint32_t high);
int variant_compat_bound_ok(uint64_t base, uint64_t length);
int variant_native_bound_ok(uint64_t base, uint64_t length);
int variant_extent_ok(uint64_t base, uint64_t length);

#endif
