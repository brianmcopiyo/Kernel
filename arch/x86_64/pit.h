#ifndef ARCH_X86_64_PIT_H
#define ARCH_X86_64_PIT_H

#include <stdint.h>

#define PIT_IRQ 0U
#define PIT_VECTOR 0x20U

void pit_init(uint32_t frequency_hz);
void __attribute__((no_caller_saved_registers)) pit_handle_interrupt(void);
uint64_t pit_get_ticks(void);
uint32_t pit_get_frequency(void);
void pit_sleep_ticks(uint64_t ticks);

#endif
