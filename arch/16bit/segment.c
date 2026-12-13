#include "width.h"

static uint16_t port_inw16(uint16_t port) {
    uint16_t value;
    __asm__ volatile("inw %1, %0" : "=a"(value) : "Nd"(port) : "memory");
    return value;
}

static void port_outw16(uint16_t port, uint16_t value) {
    __asm__ volatile("outw %0, %1" : : "a"(value), "Nd"(port) : "memory");
}

uint16_t variant_mask16(uint32_t value) {
    return (uint16_t)(value & ARCH_PORT_MASK);
}

uint16_t variant_port_read16(arch_port_t port) {
    return variant_mask16(port_inw16((uint16_t)port));
}

void variant_port_write16(arch_port_t port, uint16_t value) {
    port_outw16((uint16_t)port, variant_mask16(value));
}

arch_offset_t variant_offset16(uint32_t value) {
    return (arch_offset_t)(value & ARCH_OFFSET_MASK);
}

arch_offset_t variant_offset16_add(arch_offset_t base, arch_offset_t delta) {
    return variant_offset16((uint32_t)base + (uint32_t)delta);
}

arch_offset_t variant_offset16_add_sat(arch_offset_t base, arch_offset_t delta) {
    uint32_t sum = (uint32_t)base + (uint32_t)delta;
    if (sum > ARCH_OFFSET_MASK) {
        return (arch_offset_t)ARCH_OFFSET_MASK;
    }
    return (arch_offset_t)sum;
}

int variant_segment_fits(arch_segment_t segment, arch_offset_t offset) {
    uint32_t base = (uint32_t)segment << ARCH_SEGMENT_SHIFT;
    uint32_t off = (uint32_t)variant_offset16(offset);
    if (base > ARCH_REAL_LIMIT) {
        return 0;
    }
    if (off > ARCH_REAL_LIMIT - base) {
        return 0;
    }
    return 1;
}

arch_offset_t variant_align16_up(arch_offset_t offset) {
    arch_offset_t masked = variant_offset16(offset);
    if ((masked & 1U) != 0U) {
        return variant_offset16_add(masked, 1U);
    }
    return masked;
}

arch_offset_t variant_para_align16(arch_offset_t offset) {
    return (arch_offset_t)(variant_offset16(offset) & ARCH_PARA_ALIGN_MASK);
}

arch_linear_t variant_segment_address(arch_segment_t segment, arch_offset_t offset) {
    arch_linear_t linear = ((arch_linear_t)segment << ARCH_SEGMENT_SHIFT) +
                           (arch_linear_t)variant_offset16(offset);
    return linear & ARCH_REAL_LIMIT;
}

arch_linear_t variant_cs_ip(arch_segment_t cs, arch_offset_t ip) {
    return variant_segment_address(cs, ip);
}

arch_linear_t variant_ds_si(arch_segment_t ds, arch_offset_t si) {
    return variant_segment_address(ds, si);
}

int variant_self_test(void) {
    arch_offset_t wrapped = variant_offset16_add(0xFFF0U, 0x0020U);
    arch_linear_t code_addr = variant_cs_ip(0x07C0U, 0x0100U);
    arch_linear_t data_addr = variant_ds_si(0x1000U, wrapped);
    arch_offset_t aligned = variant_align16_up(0x0013U);
    arch_offset_t para = variant_para_align16(0x0013U);
    if (wrapped != 0x0010U || code_addr != 0x07D00U || data_addr != 0x10010U) {
        return -1;
    }
    if (aligned != 0x0014U) {
        return -1;
    }
    if (para != 0x0010U) {
        return -1;
    }
    if (variant_segment_address(0x1234U, 0x0000U) != 0x12340U) {
        return -1;
    }
    if (variant_mask16(0x1FFFFU) != 0xFFFFU || variant_offset16(0x12345U) != 0x2345U) {
        return -1;
    }
    if (!variant_extent_ok(0x1000ULL, 0x0020ULL) || variant_extent_ok(0xFFF0ULL, 0x0020ULL)) {
        return -1;
    }
    if (variant_offset16_add_sat(0xFFF0U, 0x0020U) != 0xFFFFU) {
        return -1;
    }
    if (variant_segment_fits(0xFFFFU, 0xFFFFU) != 0 || variant_segment_fits(0x07C0U, 0x0100U) != 1) {
        return -1;
    }
    return 0;
}
