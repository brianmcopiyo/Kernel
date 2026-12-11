#include "width.h"

int variant_bridge_narrow_ok(uint64_t value) {
    return value <= ARCH_COMPAT_LIMIT ? 1 : 0;
}

uint32_t variant_bridge_narrow(uint64_t value) {
    return (uint32_t)(value & ARCH_COMPAT_LIMIT);
}

uint64_t variant_bridge_widen(uint32_t value) {
    return (uint64_t)value;
}

int variant_bridge_widen_ok(uint32_t value) {
    return variant_bridge_narrow(variant_bridge_widen(value)) == value ? 1 : 0;
}

int variant_compat_trunc_ok(uint64_t native) {
    return variant_bridge_narrow_ok(native);
}

arch_descriptor64_t variant_descriptor_bridge(arch_descriptor32_t descriptor, uint32_t high) {
    return variant_bridge_widen(descriptor) | (variant_bridge_widen(high) << 32);
}

arch_addr_t variant_address_bridge(uint32_t low, uint32_t high) {
    return variant_bridge_widen(low) | (variant_bridge_widen(high) << 32);
}

int variant_compat_bound_ok(uint64_t base, uint64_t length) {
    if (length == 0ULL || base > ARCH_COMPAT_LIMIT) {
        return 0;
    }
    if (base + length < base) {
        return 0;
    }
    if (base + length - 1ULL > ARCH_COMPAT_LIMIT) {
        return 0;
    }
    return 1;
}

int variant_native_bound_ok(uint64_t base, uint64_t length) {
    uint64_t end;
    uint64_t high;
    if (length == 0ULL || base + length < base) {
        return 0;
    }
    high = base >> 48;
    if (((base >> ARCH_CANONICAL_SIGN) & 1ULL) != 0ULL) {
        if (high != ARCH_CANONICAL_HIGH) {
            return 0;
        }
    } else if (high != 0ULL) {
        return 0;
    }
    end = base + length - 1ULL;
    high = end >> 48;
    if (((end >> ARCH_CANONICAL_SIGN) & 1ULL) != 0ULL) {
        return high == ARCH_CANONICAL_HIGH ? 1 : 0;
    }
    return high == 0ULL ? 1 : 0;
}

int variant_extent_ok(uint64_t base, uint64_t length) {
    if (variant_compat_bound_ok(base, length)) {
        return 1;
    }
    return variant_native_bound_ok(base, length);
}
