#include "width.h"
#include "../variant.h"
#include "../x86_64/cpu.h"
#include <stdint.h>

static volatile uint64_t g_longmode_marker = ARCH_KERNEL_BASE;
static volatile uint32_t g_longmode_flags = 0u;

void arch_x86_64_simd_enable(void) {
    cpu_enable_simd();
}

void arch_x86_64_halt_forever(void) {
    cpu_halt_forever();
}

uint64_t kernel64_longmode_marker(void) {
    return g_longmode_marker;
}

int kernel64_profile_ready(void) {
    if (!variant_self_check_ok()) {
        return 0;
    }
    if (!variant_kernel_bound_ok(ARCH_KERNEL_BASE)) {
        return 0;
    }
    if (!variant_hhdm_bound_ok(ARCH_HHDM_BASE_MIN)) {
        return 0;
    }
    if (!variant_dma_bound_ok(0x1000ULL, 0x1000ULL)) {
        return 0;
    }
    g_longmode_flags = 1u;
    return 1;
}

uint32_t kernel64_profile_flags(void) {
    return g_longmode_flags;
}
