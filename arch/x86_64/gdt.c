#include "gdt.h"

static struct gdt_entry gdt_table[3];
static struct gdt_descriptor gdt_ptr;

static void gdt_set_entry(int index, uint32_t base, uint32_t limit, uint8_t access, uint8_t granularity) {
    gdt_table[index].limit_low = (uint16_t)(limit & 0xFFFFU);
    gdt_table[index].base_low = (uint16_t)(base & 0xFFFFU);
    gdt_table[index].base_mid = (uint8_t)((base >> 16) & 0xFFU);
    gdt_table[index].access = access;
    gdt_table[index].granularity = (uint8_t)(((limit >> 16) & 0x0FU) | (granularity & 0xF0U));
    gdt_table[index].base_high = (uint8_t)((base >> 24) & 0xFFU);
}

static void gdt_load_segments(void) {
    __asm__ volatile (
        "lgdt %0\n\t"
        "push %1\n\t"
        "lea 1f(%%rip), %%rax\n\t"
        "push %%rax\n\t"
        "lretq\n\t"
        "1:\n\t"
        "mov %2, %%ds\n\t"
        "mov %2, %%es\n\t"
        "mov %2, %%fs\n\t"
        "mov %2, %%gs\n\t"
        "mov %2, %%ss\n\t"
        :
        : "m"(gdt_ptr), "i"(GDT_KERNEL_CODE_SELECTOR), "r"((uint16_t)GDT_KERNEL_DATA_SELECTOR)
        : "rax", "memory"
    );
}

int x86_64_machine_support_ready(void) {
    uint64_t cr0 = 0;
    uint64_t cr3 = 0;
    uint64_t cs = 0;
    __asm__ volatile ("mov %%cr0, %0" : "=r"(cr0));
    __asm__ volatile ("mov %%cr3, %0" : "=r"(cr3));
    __asm__ volatile ("mov %%cs, %0" : "=r"(cs));
    if ((cr0 & 1ULL) == 0ULL) {
        return 0;
    }
    if ((cr0 & (1ULL << 31)) == 0ULL) {
        return 0;
    }
    if (cr3 == 0ULL) {
        return 0;
    }
    if (cs == 0ULL) {
        return 0;
    }
    return 1;
}

void gdt_init(void) {
    gdt_set_entry(0, 0, 0, 0x00, 0x00);
    gdt_set_entry(1, 0, 0xFFFFF, 0x9A, 0xA0);
    gdt_set_entry(2, 0, 0xFFFFF, 0x92, 0xC0);

    gdt_ptr.limit = (uint16_t)(sizeof(gdt_table) - 1);
    gdt_ptr.base = (uint64_t)(uintptr_t)&gdt_table[0];

    gdt_load_segments();
}
