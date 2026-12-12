#ifndef ARCH_8BIT_IRQ_H
#define ARCH_8BIT_IRQ_H

#include <stdint.h>
#include "width.h"

#define IRQ8_COUNT 8U
#define IRQ8_BANK 0U
#define IRQ8_TIMER 1U
#define IRQ8_SERIAL 2U
#define IRQ8_BUS 3U

void irq8_init(void);
void irq8_raise(uint8_t line);
void irq8_clear(uint8_t line);
void irq8_mask(uint8_t line);
void irq8_unmask(uint8_t line);
int irq8_pending(uint8_t line);
int irq8_masked(uint8_t line);
uint8_t irq8_pending_mask(void);
uint8_t irq8_enable_mask(void);
uint8_t irq8_bank_status(void);
void irq8_set_bank_status(uint8_t status);
int irq8_self_test(void);

#endif
