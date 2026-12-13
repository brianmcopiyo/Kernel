#ifndef DRIVERS_INPUT_PS2_MOUSE_H
#define DRIVERS_INPUT_PS2_MOUSE_H

#include <stdint.h>

#define PS2_MOUSE_IRQ 12U
#define PS2_MOUSE_VECTOR 0x2CU

void ps2_mouse_init(void);
void __attribute__((no_caller_saved_registers)) ps2_mouse_handle_interrupt(void);
void ps2_mouse_drain(void);
void ps2_mouse_warp(int32_t x, int32_t y);
void ps2_mouse_set_coords(int32_t x, int32_t y);
int ps2_mouse_ready(void);
int32_t ps2_mouse_x(void);
int32_t ps2_mouse_y(void);
uint8_t ps2_mouse_buttons(void);

#endif
