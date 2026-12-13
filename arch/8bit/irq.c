#include "irq.h"

static uint8_t irq8_pending_bits = 0;
static uint8_t irq8_enable_bits = 0xFFU;
static uint8_t irq8_bank_flags = 0;

void irq8_init(void) {
    irq8_pending_bits = 0;
    irq8_enable_bits = 0xFFU;
    irq8_bank_flags = 0;
}

void irq8_raise(uint8_t line) {
    uint8_t bit;
    if (line >= IRQ8_COUNT) {
        return;
    }
    bit = (uint8_t)(1U << line);
    if ((irq8_enable_bits & bit) != 0U) {
        irq8_pending_bits = (uint8_t)(irq8_pending_bits | bit);
    }
}

void irq8_clear(uint8_t line) {
    uint8_t bit;
    if (line >= IRQ8_COUNT) {
        return;
    }
    bit = (uint8_t)(1U << line);
    irq8_pending_bits = (uint8_t)(irq8_pending_bits & (uint8_t)~bit);
}

void irq8_mask(uint8_t line) {
    uint8_t bit;
    if (line >= IRQ8_COUNT) {
        return;
    }
    bit = (uint8_t)(1U << line);
    irq8_enable_bits = (uint8_t)(irq8_enable_bits & (uint8_t)~bit);
    irq8_clear(line);
}

void irq8_unmask(uint8_t line) {
    uint8_t bit;
    if (line >= IRQ8_COUNT) {
        return;
    }
    bit = (uint8_t)(1U << line);
    irq8_enable_bits = (uint8_t)(irq8_enable_bits | bit);
}

int irq8_pending(uint8_t line) {
    uint8_t bit;
    if (line >= IRQ8_COUNT) {
        return 0;
    }
    bit = (uint8_t)(1U << line);
    return ((irq8_pending_bits & bit) != 0U) ? 1 : 0;
}

int irq8_masked(uint8_t line) {
    uint8_t bit;
    if (line >= IRQ8_COUNT) {
        return 1;
    }
    bit = (uint8_t)(1U << line);
    return ((irq8_enable_bits & bit) == 0U) ? 1 : 0;
}

uint8_t irq8_pending_mask(void) {
    return irq8_pending_bits;
}

uint8_t irq8_enable_mask(void) {
    return irq8_enable_bits;
}

uint8_t irq8_bank_status(void) {
    return irq8_bank_flags;
}

void irq8_set_bank_status(uint8_t status) {
    irq8_bank_flags = variant_mask8(status);
}

int irq8_self_test(void) {
    irq8_init();
    irq8_raise(IRQ8_TIMER);
    if (!irq8_pending(IRQ8_TIMER) || irq8_pending_mask() == 0U) {
        return -1;
    }
    irq8_mask(IRQ8_TIMER);
    if (!irq8_masked(IRQ8_TIMER) || irq8_pending(IRQ8_TIMER)) {
        return -1;
    }
    irq8_unmask(IRQ8_TIMER);
    irq8_raise(IRQ8_TIMER);
    if (!irq8_pending(IRQ8_TIMER)) {
        return -1;
    }
    irq8_clear(IRQ8_TIMER);
    if (irq8_pending(IRQ8_TIMER)) {
        return -1;
    }
    irq8_set_bank_status(0xA5U);
    if (irq8_bank_status() != 0xA5U) {
        return -1;
    }
    irq8_raise(IRQ8_BANK);
    if ((irq8_pending_mask() & (uint8_t)(1U << IRQ8_BANK)) == 0U) {
        return -1;
    }
    irq8_raise(IRQ8_COUNT);
    if (irq8_pending(IRQ8_COUNT) != 0) {
        return -1;
    }
    return 0;
}
