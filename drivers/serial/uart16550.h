#ifndef DRIVERS_SERIAL_UART16550_H
#define DRIVERS_SERIAL_UART16550_H

#include <stddef.h>
#include <stdint.h>

#define COM1_BASE_PORT 0x3F8

void uart16550_init(uint16_t base_port);
void __attribute__((no_caller_saved_registers)) uart16550_putc(uint16_t base_port, char c);
void uart16550_write(uint16_t base_port, const char *buf, size_t len);
void __attribute__((no_caller_saved_registers)) uart16550_puts(uint16_t base_port, const char *str);
int uart16550_rx_ready(uint16_t base_port);
int uart16550_try_getc(uint16_t base_port, char *out);

#endif
