#include "ps2_keyboard.h"
#include "../../arch/x86_64/io.h"
#include "../../arch/x86_64/pic.h"
#include "../console/console.h"

#define PS2_DATA_PORT   0x60U
#define PS2_STATUS_PORT 0x64U
#define PS2_STATUS_OBF  0x01U

static keyboard_char_callback_t char_callback = 0;
static uint8_t shift_held = 0;
static uint8_t extended_scancode = 0;
static char key_queue[64];
static volatile uint32_t key_head = 0;
static volatile uint32_t key_tail = 0;

static char __attribute__((always_inline, no_caller_saved_registers)) apply_shift(char c) {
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

static void __attribute__((no_caller_saved_registers)) emit_char(char c) {
    uint32_t next = (key_head + 1U) % 64U;
    if (next == key_tail) {
        return;
    }
    key_queue[key_head] = c;
    key_head = next;
}

void ps2_keyboard_drain(void) {
    while (key_tail != key_head) {
        char c = key_queue[key_tail];
        key_tail = (key_tail + 1U) % 64U;
        if (char_callback != 0) {
            char_callback(c);
        } else {
            console_putc(c);
        }
    }
}

void ps2_keyboard_init(void) {
    while ((port_inb(PS2_STATUS_PORT) & PS2_STATUS_OBF) != 0) {
        (void)port_inb(PS2_DATA_PORT);
    }
    pic_clear_mask(PS2_KEYBOARD_IRQ);
}

void ps2_keyboard_set_callback(keyboard_char_callback_t cb) {
    char_callback = cb;
}

void __attribute__((no_caller_saved_registers)) ps2_keyboard_handle_interrupt(void) {
    if ((port_inb(PS2_STATUS_PORT) & PS2_STATUS_OBF) != 0) {
        uint8_t scancode = port_inb(PS2_DATA_PORT);
        if (scancode == 0xE0U) {
            extended_scancode = 1;
        } else if (extended_scancode != 0) {
            extended_scancode = 0;
            if ((scancode & 0x80U) == 0) {
                char arrow = 0;
                if (scancode == 0x48U) {
                    arrow = 'A';
                } else if (scancode == 0x50U) {
                    arrow = 'B';
                } else if (scancode == 0x4DU) {
                    arrow = 'C';
                } else if (scancode == 0x4BU) {
                    arrow = 'D';
                }
                if (arrow != 0) {
                    emit_char('\x1b');
                    emit_char('[');
                    emit_char(arrow);
                }
            }
        } else if (scancode == 0x2AU || scancode == 0x36U) {
            shift_held = 1;
        } else if (scancode == 0xAAU || scancode == 0xB6U) {
            shift_held = 0;
        } else if ((scancode & 0x80U) == 0 && scancode < 128U) {
            char c = scancode_set1[scancode];
            if (c != 0) {
                if (shift_held != 0) {
                    c = apply_shift(c);
                }
                emit_char(c);
            }
        }
    }
    pic_send_eoi(PS2_KEYBOARD_IRQ);
}
