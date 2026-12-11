#include "pic.h"
#include "io.h"

#define PIC1_CMD  0x20U
#define PIC1_DATA 0x21U
#define PIC2_CMD  0xA0U
#define PIC2_DATA 0xA1U

#define ICW1_INIT 0x10U
#define ICW1_ICW4 0x01U
#define ICW4_8086 0x01U
#define PIC_EOI   0x20U

void pic_init(void) {
    uint8_t mask1 = port_inb(PIC1_DATA);
    uint8_t mask2 = port_inb(PIC2_DATA);
    (void)mask1;
    (void)mask2;

    port_outb(PIC1_CMD, ICW1_INIT | ICW1_ICW4);
    port_outb(PIC2_CMD, ICW1_INIT | ICW1_ICW4);

    port_outb(PIC1_DATA, PIC1_VECTOR_OFFSET);
    port_outb(PIC2_DATA, PIC2_VECTOR_OFFSET);

    port_outb(PIC1_DATA, 0x04U);
    port_outb(PIC2_DATA, 0x02U);

    port_outb(PIC1_DATA, ICW4_8086);
    port_outb(PIC2_DATA, ICW4_8086);

    port_outb(PIC1_DATA, 0xFFU);
    port_outb(PIC2_DATA, 0xFFU);
}

void pic_send_eoi(uint8_t irq) {
    if (irq >= 8U) {
        port_outb(PIC2_CMD, PIC_EOI);
    }
    port_outb(PIC1_CMD, PIC_EOI);
}

void pic_set_mask(uint8_t irq_line) {
    uint16_t port = (irq_line < 8U) ? PIC1_DATA : PIC2_DATA;
    uint8_t shift = (irq_line < 8U) ? irq_line : (uint8_t)(irq_line - 8U);
    uint8_t value = (uint8_t)(port_inb(port) | (1U << shift));
    port_outb(port, value);
}

void pic_clear_mask(uint8_t irq_line) {
    uint16_t port = (irq_line < 8U) ? PIC1_DATA : PIC2_DATA;
    uint8_t shift = (irq_line < 8U) ? irq_line : (uint8_t)(irq_line - 8U);
    uint8_t value = (uint8_t)(port_inb(port) & ~(1U << shift));
    port_outb(port, value);
}
