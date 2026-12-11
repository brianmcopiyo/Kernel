#include "ps2_keyboard.h"
#include "../../arch/x86_64/io.h"
#include "../../arch/x86_64/pic.h"
#include "../console/console.h"

#define PS2_DATA_PORT   0x60U
#define PS2_STATUS_PORT 0x64U
#define PS2_STATUS_OBF  0x01U

static keyboard_char_callback_t char_callback = 0;
static uint8_t shift_held = 0;

static char apply_shift(char c) {
    if (c >= 'a' && c <= 'z') {
        return (char)(c - 'a' + 'A');
    }
    switch (c) {
        case '1': return '!';
        case '2': return '@';
        case '3': return '#';
        case '4': return '$';
        case '5': return '%';
        case '6': return '^';
        case '7': return '&';
        case '8': return '*';
        case '9': return '(';
        case '0': return ')';
        case '-': return '_';
        case '=': return '+';
        case '[': return '{';
        case ']': return '}';
        case '\\': return '|';
        case ';': return ':';
        case '\'': return '"';
        case '`': return '~';
        case ',': return '<';
        case '.': return '>';
        case '/': return '?';
        default: return c;
    }
}

static const char scancode_set1[128] = {
    0, 0, '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', '\b', '\t',
    'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']', '\n', 0, 'a', 's',
    'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'', '`', 0, '\\', 'z', 'x', 'c', 'v',
    'b', 'n', 'm', ',', '.', '/', 0, '*', 0, ' ', 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, '-', 0, 0, 0, '+', 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0
};

void ps2_keyboard_init(void) {
    while ((port_inb(PS2_STATUS_PORT) & PS2_STATUS_OBF) != 0) {
        (void)port_inb(PS2_DATA_PORT);
    }
    pic_clear_mask(PS2_KEYBOARD_IRQ);
}

void ps2_keyboard_set_callback(keyboard_char_callback_t cb) {
    char_callback = cb;
}

void ps2_keyboard_handle_interrupt(void) {
    if ((port_inb(PS2_STATUS_PORT) & PS2_STATUS_OBF) != 0) {
        uint8_t scancode = port_inb(PS2_DATA_PORT);
        if (scancode == 0x2AU || scancode == 0x36U) {
            shift_held = 1;
        } else if (scancode == 0xAAU || scancode == 0xB6U) {
            shift_held = 0;
        } else if ((scancode & 0x80U) == 0 && scancode < 128U) {
            char c = scancode_set1[scancode];
            if (c != 0) {
                if (shift_held != 0) {
                    c = apply_shift(c);
                }
                if (char_callback != 0) {
                    char_callback(c);
                } else {
                    console_putc(c);
                }
            }
        }
    }
    pic_send_eoi(PS2_KEYBOARD_IRQ);
}
