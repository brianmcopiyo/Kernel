#include "idt.h"
#include "gdt.h"
#include "cpu.h"
#include "pic.h"
#include "pit.h"
#include "../../drivers/serial/uart16550.h"
#include "../../drivers/input/ps2_keyboard.h"

static struct idt_entry idt_table[IDT_VECTOR_COUNT];
static struct idt_descriptor idt_ptr;

__attribute__((interrupt))
static void exception_divide_error(struct interrupt_frame *frame) {
    (void)frame;
    uart16550_puts(COM1_BASE_PORT, "Exception: Divide Error (#DE)\n");
    cpu_halt_forever();
}

__attribute__((interrupt))
static void exception_breakpoint(struct interrupt_frame *frame) {
    (void)frame;
    uart16550_puts(COM1_BASE_PORT, "Exception: Breakpoint (#BP)\n");
}

__attribute__((interrupt))
static void exception_general_protection(struct interrupt_frame *frame, uint64_t error_code) {
    (void)frame;
    (void)error_code;
    uart16550_puts(COM1_BASE_PORT, "Exception: General Protection (#GP)\n");
    cpu_halt_forever();
}

__attribute__((interrupt))
static void exception_page_fault(struct interrupt_frame *frame, uint64_t error_code) {
    (void)frame;
    (void)error_code;
    uart16550_puts(COM1_BASE_PORT, "Exception: Page Fault (#PF)\n");
    cpu_halt_forever();
}

__attribute__((interrupt))
static void exception_double_fault(struct interrupt_frame *frame, uint64_t error_code) {
    (void)frame;
    (void)error_code;
    uart16550_puts(COM1_BASE_PORT, "Exception: Double Fault (#DF)\n");
    cpu_halt_forever();
}

__attribute__((interrupt))
static void irq_pit_timer(struct interrupt_frame *frame) {
    (void)frame;
    pit_handle_interrupt();
}

__attribute__((interrupt))
static void irq_spurious_master(struct interrupt_frame *frame) {
    (void)frame;
    pic_send_eoi(7U);
}

__attribute__((interrupt))
static void irq_ps2_keyboard(struct interrupt_frame *frame) {
    (void)frame;
    ps2_keyboard_handle_interrupt();
}

void idt_set_gate(uint8_t vector, uint64_t handler, uint16_t selector, uint8_t type_attr, uint8_t ist) {
    idt_table[vector].offset_low = (uint16_t)(handler & 0xFFFFU);
    idt_table[vector].selector = selector;
    idt_table[vector].ist = (uint8_t)(ist & 0x07U);
    idt_table[vector].type_attr = type_attr;
    idt_table[vector].offset_mid = (uint16_t)((handler >> 16) & 0xFFFFU);
    idt_table[vector].offset_high = (uint32_t)((handler >> 32) & 0xFFFFFFFFU);
    idt_table[vector].reserved = 0;
}

void idt_init(void) {
    for (int i = 0; i < IDT_VECTOR_COUNT; i++) {
        idt_set_gate((uint8_t)i, 0, GDT_KERNEL_CODE_SELECTOR, 0, 0);
    }

    idt_set_gate(0, (uint64_t)(uintptr_t)exception_divide_error, GDT_KERNEL_CODE_SELECTOR, IDT_GATE_INTERRUPT, 0);
    idt_set_gate(3, (uint64_t)(uintptr_t)exception_breakpoint, GDT_KERNEL_CODE_SELECTOR, IDT_GATE_INTERRUPT, 0);
    idt_set_gate(8, (uint64_t)(uintptr_t)exception_double_fault, GDT_KERNEL_CODE_SELECTOR, IDT_GATE_INTERRUPT, 0);
    idt_set_gate(13, (uint64_t)(uintptr_t)exception_general_protection, GDT_KERNEL_CODE_SELECTOR, IDT_GATE_INTERRUPT, 0);
    idt_set_gate(14, (uint64_t)(uintptr_t)exception_page_fault, GDT_KERNEL_CODE_SELECTOR, IDT_GATE_INTERRUPT, 0);

    idt_set_gate(PIT_VECTOR, (uint64_t)(uintptr_t)irq_pit_timer, GDT_KERNEL_CODE_SELECTOR, IDT_GATE_INTERRUPT, 0);
    idt_set_gate(PIC1_VECTOR_OFFSET + 7U, (uint64_t)(uintptr_t)irq_spurious_master, GDT_KERNEL_CODE_SELECTOR, IDT_GATE_INTERRUPT, 0);
    idt_set_gate(PS2_KEYBOARD_VECTOR, (uint64_t)(uintptr_t)irq_ps2_keyboard, GDT_KERNEL_CODE_SELECTOR, IDT_GATE_INTERRUPT, 0);

    idt_ptr.limit = (uint16_t)(sizeof(idt_table) - 1);
    idt_ptr.base = (uint64_t)(uintptr_t)&idt_table[0];

    __asm__ volatile ("lidt %0" : : "m"(idt_ptr) : "memory");
}
