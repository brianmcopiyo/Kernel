#include "internal.h"

void console_init(uint32_t fg_rgb, uint32_t bg_rgb) {
    struct framebuffer_info fb = framebuffer_get_info();
    font_layout_init();
    console_recompute_grid(&fb);
    if (fb_active) {
        fg_color = framebuffer_pack_rgb((uint8_t)((fg_rgb >> 16) & 0xFFU),
                                        (uint8_t)((fg_rgb >> 8) & 0xFFU),
                                        (uint8_t)(fg_rgb & 0xFFU));
        bg_color = framebuffer_pack_rgb((uint8_t)((bg_rgb >> 16) & 0xFFU),
                                        (uint8_t)((bg_rgb >> 8) & 0xFFU),
                                        (uint8_t)(bg_rgb & 0xFFU));
        framebuffer_clear(bg_color);
    } else {
        fg_color = framebuffer_pack_rgb((uint8_t)((fg_rgb >> 16) & 0xFFU),
                                        (uint8_t)((fg_rgb >> 8) & 0xFFU),
                                        (uint8_t)(fg_rgb & 0xFFU));
    }
    default_fg_color = fg_color;
    console_keep_clear();
    ansi_state = ANSI_NONE;
    ansi_len = 0;
    cursor_col = 0;
    cursor_row = 0;
}

void console_route_display(void) {
    console_refresh_display();
}

void console_save_cursor(uint64_t *col, uint64_t *row) {
    if (col != 0) {
        *col = cursor_col;
    }
    if (row != 0) {
        *row = cursor_row;
    }
}

void console_restore_cursor(uint64_t col, uint64_t row) {
    cursor_col = col;
    cursor_row = row;
    console_clamp_cursor();
}

void console_get_dimensions(uint64_t *cols, uint64_t *rows) {
    if (cols != 0) {
        *cols = max_cols;
    }
    if (rows != 0) {
        *rows = max_rows;
    }
}

void console_refresh_display(void) {
    struct framebuffer_info fb = framebuffer_get_info();
    console_recompute_grid(&fb);
    if (fb_active) {
        if (cursor_col >= max_cols) {
            cursor_col = 0;
        }
        if (cursor_row >= max_rows) {
            cursor_row = max_rows > 0 ? max_rows - 1 : 0;
        }
    }
}

void console_putc(char c) {
    void (*sink)(char c) = char_sink;
    if (sink != 0) {
        sink(c);
        return;
    }

    uart16550_putc(COM1_BASE_PORT, c);

    if (ansi_state == ANSI_NONE) {
        if ((unsigned char)c == 0x1BU) {
            ansi_state = ANSI_ESC;
            return;
        }
        console_draw_char(c);
        return;
    }

    if (ansi_state == ANSI_ESC) {
        if (c == '[') {
            ansi_state = ANSI_CSI;
            ansi_len = 0;
            return;
        }
        ansi_state = ANSI_NONE;
        return;
    }

    if ((c >= '0' && c <= '9') || c == ';') {
        if (ansi_len + 1U < sizeof(ansi_buf)) {
            ansi_buf[ansi_len++] = c;
        }
        return;
    }

    if (c == 'm') {
        console_apply_sgr(ansi_buf, ansi_len);
    }
    ansi_state = ANSI_NONE;
    ansi_len = 0;
}

void console_puts(const char *str) {
    if (str == 0) {
        return;
    }
    while (*str != '\0') {
        console_putc(*str++);
    }
}

void console_put_hex16(uint16_t value) {
    const char hex_chars[] = "0123456789ABCDEF";
    console_puts("0x");
    for (int shift = 12; shift >= 0; shift -= 4) {
        console_putc(hex_chars[(value >> shift) & 0xFU]);
    }
}

void console_put_hex64(uint64_t value) {
    const char hex_chars[] = "0123456789ABCDEF";
    console_puts("0x");
    for (int shift = 60; shift >= 0; shift -= 4) {
        console_putc(hex_chars[(value >> shift) & 0xFU]);
    }
}

void console_put_dec(uint64_t value) {
    char buf[21];
    int idx = 0;
    if (value == 0) {
        console_putc('0');
        return;
    }
    while (value > 0 && idx < 20) {
        buf[idx++] = (char)('0' + (value % 10U));
        value /= 10U;
    }
    while (idx > 0) {
        console_putc(buf[--idx]);
    }
}
