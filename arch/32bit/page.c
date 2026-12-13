#include "width.h"

static uint32_t port_inl32(uint16_t port) {
    uint32_t value;
    __asm__ volatile("inl %1, %0" : "=a"(value) : "Nd"(port) : "memory");
    return value;
}

static void port_outl32(uint16_t port, uint32_t value) {
    __asm__ volatile("outl %0, %1" : : "a"(value), "Nd"(port) : "memory");
}

uint32_t variant_mask32(uint64_t value) {
    return (uint32_t)(value & ARCH_ADDR_LIMIT);
}

arch_reg_t variant_reg_load32(arch_reg_t value) {
    return value;
}

arch_reg_t variant_reg_store32(arch_reg_t value) {
    return variant_mask32(value);
}

uint32_t variant_port_read32(arch_port_t port) {
    return port_inl32((uint16_t)port);
}

void variant_port_write32(arch_port_t port, uint32_t value) {
    port_outl32((uint16_t)port, variant_mask32(value));
}

arch_page_t variant_page_index(arch_addr_t address) {
    return address / ARCH_PAGE_SIZE;
}

arch_page_t variant_page_dir_index(arch_addr_t address) {
    return (address >> ARCH_PAGE_DIR_SHIFT) & ARCH_PAGE_INDEX_MASK;
}

arch_page_t variant_page_table_index(arch_addr_t address) {
    return (address >> ARCH_PAGE_TABLE_SHIFT) & ARCH_PAGE_INDEX_MASK;
}

arch_page_t variant_page_offset32(arch_addr_t address) {
    return address & ARCH_PAGE_OFFSET_MASK;
}

arch_addr_t variant_page_align(arch_addr_t address) {
    return address & ARCH_PAGE_MASK;
}

int variant_span32_ok(uint32_t base, uint32_t length) {
    if (length == 0U) {
        return 0;
    }
    if (base + length < base) {
        return 0;
    }
    return 1;
}

int variant_mul32_ok(uint32_t left, uint32_t right, uint32_t *out) {
    if (left != 0U && right > (0xFFFFFFFFU / left)) {
        return 0;
    }
    if (out) {
        *out = left * right;
    }
    return 1;
}

arch_descriptor_t variant_descriptor_pack(arch_addr_t base, uint32_t limit, uint32_t access, uint32_t flags) {
    arch_descriptor_t descriptor = 0;
    descriptor |= (arch_descriptor_t)(limit & 0xFFFFU);
    descriptor |= ((arch_descriptor_t)(base & 0xFFFFU)) << 16;
    descriptor |= ((arch_descriptor_t)((base >> 16) & 0xFFU)) << 32;
    descriptor |= ((arch_descriptor_t)(access & 0xFFU)) << 40;
    descriptor |= ((arch_descriptor_t)((limit >> 16) & 0x0FU)) << 48;
    descriptor |= ((arch_descriptor_t)(flags & 0x0FU)) << 52;
    descriptor |= ((arch_descriptor_t)((base >> 24) & 0xFFU)) << 56;
    return descriptor;
}

arch_descriptor_t variant_gate_pack(arch_addr_t offset, uint32_t selector, uint32_t access) {
    arch_descriptor_t descriptor = 0;
    descriptor |= (arch_descriptor_t)(offset & 0xFFFFU);
    descriptor |= ((arch_descriptor_t)(selector & 0xFFFFU)) << 16;
    descriptor |= ((arch_descriptor_t)(access & 0xFFU)) << 40;
    descriptor |= ((arch_descriptor_t)((offset >> 16) & 0xFFFFU)) << 48;
    return descriptor;
}

int variant_self_test(void) {
    arch_addr_t sample = 0xC0401080U;
    arch_addr_t aligned = variant_page_align(sample);
    if (aligned != 0xC0401000U) {
        return -1;
    }
    if (variant_page_dir_index(sample) != 769U || variant_page_table_index(sample) != 1U) {
        return -1;
    }
    if (variant_page_offset32(sample) != 0x080U || variant_page_index(sample) != 0xC0401U) {
        return -1;
    }
    if (variant_reg_store32(variant_reg_load32(aligned)) != aligned) {
        return -1;
    }
    if (variant_descriptor_pack(0x00000000U, 0x000FFFFFU, 0x9AU, 0x0CU) == 0) {
        return -1;
    }
    if (variant_gate_pack(0xC0001234U, 0x0008U, 0x8EU) == 0) {
        return -1;
    }
    if (variant_gate_pack(0xC0002000U, 0x0008U, 0x8FU) == 0) {
        return -1;
    }
    if (variant_gate_pack(0xC0003000U, 0x0018U, 0x85U) == 0) {
        return -1;
    }
    if (variant_mask32(0x1FFFFFFFFULL) != 0xFFFFFFFFU) {
        return -1;
    }
    if (!variant_extent_ok(ARCH_KERNEL_BASE, (uint64_t)ARCH_PAGE_SIZE)) {
        return -1;
    }
    if (variant_extent_ok(0xFFFFFFFFULL, 0x10ULL)) {
        return -1;
    }
    if (!variant_span32_ok(0x10U, 0x10U) || variant_span32_ok(0xFFFFFFF0U, 0x20U)) {
        return -1;
    }
    {
        uint32_t prod = 0;
        if (!variant_mul32_ok(640U, 4U, &prod) || prod != 2560U) {
            return -1;
        }
        if (variant_mul32_ok(0x80000000U, 4U, &prod)) {
            return -1;
        }
    }
    return 0;
}
