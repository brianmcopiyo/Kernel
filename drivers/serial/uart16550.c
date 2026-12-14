#include "uart16550.h"
#include "../../arch/x86_64/io.h"

#define REG_DATA(base)        ((uint16_t)((base) + 0))
#define REG_IER(base)         ((uint16_t)((base) + 1))
#define REG_FCR(base)         ((uint16_t)((base) + 2))
#define REG_LCR(base)         ((uint16_t)((base) + 3))
#define REG_MCR(base)         ((uint16_t)((base) + 4))
#define REG_LSR(base)         ((uint16_t)((base) + 5))

#define LCR_8N1               0x03
#define LCR_DLAB              0x80
#define FCR_ENABLE_CLEAR_FIFO 0xC7
#define MCR_DTR_RTS_OUT2      0x0B
#define LSR_TX_EMPTY          0x20
#define LSR_DATA_READY        0x01

void uart16550_init(uint16_t base_port) {
    port_outb(REG_IER(base_port), 0x00);
    port_outb(REG_LCR(base_port), LCR_DLAB);
    port_outb(REG_DATA(base_port), 0x01);
    port_outb(REG_IER(base_port), 0x00);
    port_outb(REG_LCR(base_port), LCR_8N1);
    port_outb(REG_FCR(base_port), FCR_ENABLE_CLEAR_FIFO);
    port_outb(REG_MCR(base_port), MCR_DTR_RTS_OUT2);
}

static inline int tx_ready(uint16_t base_port) {
    return (port_inb(REG_LSR(base_port)) & LSR_TX_EMPTY) != 0;
}

void __attribute__((no_caller_saved_registers)) uart16550_putc(uint16_t base_port, char c) {
    uint32_t spins = 0;
    if (c == '\n') {
        uart16550_putc(base_port, '\r');
    }
    while (!tx_ready(base_port)) {
        spins++;
        if (spins > 1000000U) {
            uart16550_init(base_port);
            break;
        }
        __asm__ volatile ("pause");
    }
    port_outb(REG_DATA(base_port), (uint8_t)c);
}

void uart16550_write(uint16_t base_port, const char *buf, size_t len) {
    for (size_t i = 0; i < len; i++) {
        uart16550_putc(base_port, buf[i]);
    }
}

void __attribute__((no_caller_saved_registers)) uart16550_puts(uint16_t base_port, const char *str) {
    while (*str != '\0') {
        uart16550_putc(base_port, *str++);
    }
}

int uart16550_rx_ready(uint16_t base_port) {
    return (port_inb(REG_LSR(base_port)) & LSR_DATA_READY) != 0;
}

int uart16550_try_getc(uint16_t base_port, char *out) {
    if (!uart16550_rx_ready(base_port)) {
        return 0;
    }
    if (out) {
        *out = (char)port_inb(REG_DATA(base_port));
    } else {
        (void)port_inb(REG_DATA(base_port));
    }
    return 1;
}
