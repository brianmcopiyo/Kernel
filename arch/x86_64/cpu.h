#ifndef ARCH_X86_64_CPU_H
#define ARCH_X86_64_CPU_H

#include <stdint.h>

static inline void cpu_halt(void) {
    __asm__ volatile ("hlt");
}

static inline void __attribute__((no_caller_saved_registers)) cpu_halt_forever(void) {
    for (;;) {
        __asm__ volatile ("cli; hlt");
    }
}

static inline void cpu_enable_interrupts(void) {
    __asm__ volatile ("sti");
}

static inline void cpu_disable_interrupts(void) {
    __asm__ volatile ("cli");
}

static inline uint64_t cpu_read_cr2(void) {
    uint64_t val;
    __asm__ volatile ("mov %%cr2, %0" : "=r"(val));
    return val;
}

static inline uint64_t cpu_read_cr3(void) {
    uint64_t val;
    __asm__ volatile ("mov %%cr3, %0" : "=r"(val));
    return val;
}

#endif
