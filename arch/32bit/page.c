#include "width.h"
#include "../x86_64/io.h"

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
    return port_inl((uint16_t)port);
}

void variant_port_write32(arch_port_t port, uint32_t value) {
    port_outl((uint16_t)port, variant_mask32(value));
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

arch_page_t variant_page_offset(arch_addr_t address) {
    return address & ARCH_PAGE_OFFSET_MASK;
}

arch_addr_t variant_page_align(arch_addr_t address) {
    return address & ARCH_PAGE_MASK;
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
