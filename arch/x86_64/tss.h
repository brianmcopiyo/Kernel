#ifndef ARCH_X86_64_TSS_H
#define ARCH_X86_64_TSS_H

#include <stdint.h>

#define TSS_IST_DF 1U
#define TSS_IST_NM 2U
#define TSS_IST_MC 3U
#define TSS_SELECTOR 0x18U
#define TSS_STACK_BYTES 4096U

struct __attribute__((packed)) tss64 {
    uint32_t reserved0;
    uint64_t rsp0;
    uint64_t rsp1;
    uint64_t rsp2;
    uint64_t reserved1;
    uint64_t ist1;
    uint64_t ist2;
    uint64_t ist3;
    uint64_t ist4;
    uint64_t ist5;
    uint64_t ist6;
    uint64_t ist7;
    uint64_t reserved2;
    uint16_t reserved3;
    uint16_t iomap_base;
};

void tss_init(void);
struct tss64 *tss_get(void);

#endif
