#ifndef ARCH_X86_64_PIC_H
#define ARCH_X86_64_PIC_H

#include <stdint.h>

#define PIC1_VECTOR_OFFSET 0x20U
#define PIC2_VECTOR_OFFSET 0x28U

void pic_init(void);
void __attribute__((no_caller_saved_registers)) pic_send_eoi(uint8_t irq);
void pic_set_mask(uint8_t irq_line);
void pic_clear_mask(uint8_t irq_line);

#endif
