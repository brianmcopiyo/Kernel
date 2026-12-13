#ifndef DRIVERS_INPUT_PS2_KEYBOARD_H
#define DRIVERS_INPUT_PS2_KEYBOARD_H

#include <stdint.h>

#define PS2_KEYBOARD_IRQ 1U
#define PS2_KEYBOARD_VECTOR 0x21U

typedef void (*keyboard_char_callback_t)(char c);
typedef int (*keyboard_hot_callback_t)(uint8_t scancode, uint8_t alt);

void ps2_keyboard_init(void);
void ps2_keyboard_set_callback(keyboard_char_callback_t cb);
void ps2_keyboard_set_hot_callback(keyboard_hot_callback_t cb);
void __attribute__((no_caller_saved_registers)) ps2_keyboard_handle_interrupt(void);
void ps2_keyboard_drain(void);

#endif
