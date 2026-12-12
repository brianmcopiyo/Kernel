#ifndef ARCH_X86_64_GDT_H
#define ARCH_X86_64_GDT_H

#include <stdint.h>

#define GDT_KERNEL_CODE_SELECTOR 0x08
#define GDT_KERNEL_DATA_SELECTOR 0x10
#define GDT_USER_CODE_SELECTOR 0x1B
#define GDT_USER_DATA_SELECTOR 0x23
#define GDT_TSS_SELECTOR 0x28

struct __attribute__((packed)) gdt_entry {
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t base_mid;
    uint8_t access;
    uint8_t granularity;
    uint8_t base_high;
};

struct __attribute__((packed)) gdt_tss_entry {
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t base_mid;
    uint8_t access;
    uint8_t granularity;
    uint8_t base_high;
    uint32_t base_upper;
    uint32_t reserved;
};

struct __attribute__((packed)) gdt_descriptor {
    uint16_t limit;
    uint64_t base;
};

struct tss64;

void gdt_init(void);
void gdt_load_tss(struct tss64 *tss);
uint16_t gdt_user_code_selector(void);
uint16_t gdt_user_data_selector(void);
int x86_64_machine_support_ready(void);

#endif
