#include "width.h"
#include "../variant.h"
#include "../x86_64/io.h"

extern char variant_profile_width;

static volatile uint16_t variant_probe;

uint16_t variant_mask16(uint32_t value) {
    return (uint16_t)(value & ARCH_PORT_MASK);
}

uint16_t variant_port_read16(arch_port_t port) {
    uint16_t low = port_inb((uint16_t)port);
    uint16_t high = port_inb((uint16_t)(port + 1U));
    return variant_mask16((uint32_t)low | ((uint32_t)high << 8));
}

void variant_port_write16(arch_port_t port, uint16_t value) {
    uint16_t masked = variant_mask16(value);
    port_outb((uint16_t)port, (uint8_t)(masked & 0xFFU));
    port_outb((uint16_t)(port + 1U), (uint8_t)((masked >> 8) & 0xFFU));
}

arch_offset_t variant_offset16(uint32_t value) {
    return (arch_offset_t)(value & ARCH_OFFSET_MASK);
}

arch_addr_t variant_segment_address(arch_segment_t segment, arch_offset_t offset) {
    uint32_t linear = ((uint32_t)segment << 4) + (uint32_t)offset;
    return variant_mask16(linear);
}

int variant_extent_ok(uint64_t base, uint64_t length) {
    if (length == 0ULL || length > ARCH_EXTENT_LIMIT) {
        return 0;
    }
    if (base > ARCH_ADDR_LIMIT) {
        return 0;
    }
    if (base + length < base) {
        return 0;
    }
    if (base + length - 1ULL > ARCH_ADDR_LIMIT) {
        return 0;
    }
    return 1;
}

void variant_boot_init(void) {
    variant_probe = variant_segment_address(0x0000U, variant_offset16(0x12345U));
    (void)variant_extent_ok((uint64_t)variant_probe, 32ULL);
    (void)variant_mask16(variant_probe);
}

const char *variant_profile(void) {
    return "segmented";
}

uint64_t variant_extent_span(void) {
    return 32ULL;
}

uint64_t variant_link_width(void) {
    return (uint64_t)(uintptr_t)&variant_profile_width;
}

const char *variant_name(void) {
    return ARCH_VARIANT_NAME;
}

const char *variant_label(void) {
    return ARCH_VARIANT_LABEL;
}

unsigned int variant_width_bits(void) {
    return ARCH_WIDTH_BITS;
}

unsigned int variant_word_bits(void) {
    return ARCH_WORD_BITS;
}

unsigned int variant_addr_bits(void) {
    return ARCH_ADDR_BITS;
}

uint64_t variant_kernel_base(void) {
    return ARCH_KERNEL_BASE;
}
