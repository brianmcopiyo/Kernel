#include "console.h"
#include "../gpu/font.h"
#include "../gpu/framebuffer.h"
#include "../serial/uart16550.h"

#define CONSOLE_MARGIN_X 16ULL
#define CONSOLE_MARGIN_Y 16ULL

static uint64_t cursor_col = 0;
static uint64_t cursor_row = 0;
static uint64_t max_cols = 0;
static uint64_t max_rows = 0;
static uint32_t fg_color = 0xFFFFFFFFU;
static uint32_t bg_color = 0xFF000000U;
static int fb_active = 0;

static void console_newline(void) {
    cursor_col = 0;
    cursor_row++;
    if (fb_active && max_rows > 0 && cursor_row >= max_rows) {
        struct framebuffer_info fb = framebuffer_get_info();
        uint64_t row_bytes = fb.pitch * FONT_GLYPH_HEIGHT;
        uint8_t *base = (uint8_t *)fb.address;
        uint64_t total_rows_px = fb.height;
        if (total_rows_px > FONT_GLYPH_HEIGHT) {
            uint64_t copy_bytes = (total_rows_px - FONT_GLYPH_HEIGHT) * fb.pitch;
            for (uint64_t i = 0; i < copy_bytes; i++) {
                base[i] = base[i + row_bytes];
            }
            framebuffer_fill_rect(0, fb.height - FONT_GLYPH_HEIGHT, fb.width, FONT_GLYPH_HEIGHT, bg_color);
        }
        cursor_row = max_rows - 1;
    }
}

void console_init(uint32_t fg_rgb, uint32_t bg_rgb) {
    struct framebuffer_info fb = framebuffer_get_info();
    if (fb.ready && fb.width > (CONSOLE_MARGIN_X * 2) && fb.height > (CONSOLE_MARGIN_Y * 2)) {
        fb_active = 1;
        fg_color = framebuffer_pack_rgb((uint8_t)((fg_rgb >> 16) & 0xFFU),
                                        (uint8_t)((fg_rgb >> 8) & 0xFFU),
                                        (uint8_t)(fg_rgb & 0xFFU));
        bg_color = framebuffer_pack_rgb((uint8_t)((bg_rgb >> 16) & 0xFFU),
                                        (uint8_t)((bg_rgb >> 8) & 0xFFU),
                                        (uint8_t)(bg_rgb & 0xFFU));
        max_cols = (fb.width - (CONSOLE_MARGIN_X * 2)) / FONT_GLYPH_WIDTH;
        max_rows = (fb.height - (CONSOLE_MARGIN_Y * 2)) / FONT_GLYPH_HEIGHT;
        framebuffer_clear(bg_color);
    } else {
        fb_active = 0;
    }
    cursor_col = 0;
    cursor_row = 0;
}

void console_putc(char c) {
    uart16550_putc(COM1_BASE_PORT, c);

    if (!fb_active) {
        return;
    }

    if (c == '\n') {
        console_newline();
        return;
    }

    if (c == '\r') {
        cursor_col = 0;
        return;
    }

    if (c == '\b') {
        if (cursor_col > 0) {
            cursor_col--;
            uint64_t px = CONSOLE_MARGIN_X + (cursor_col * FONT_GLYPH_WIDTH);
            uint64_t py = CONSOLE_MARGIN_Y + (cursor_row * FONT_GLYPH_HEIGHT);
            font_draw_glyph(px, py, ' ', fg_color, bg_color);
        }
        return;
    }

    if (cursor_col >= max_cols) {
        console_newline();
    }

    uint64_t px = CONSOLE_MARGIN_X + (cursor_col * FONT_GLYPH_WIDTH);
    uint64_t py = CONSOLE_MARGIN_Y + (cursor_row * FONT_GLYPH_HEIGHT);
    font_draw_glyph(px, py, c, fg_color, bg_color);
    cursor_col++;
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
    static const char hex_chars[] = "0123456789ABCDEF";
    console_puts("0x");
    for (int shift = 12; shift >= 0; shift -= 4) {
        console_putc(hex_chars[(value >> shift) & 0xFU]);
    }
}

void console_put_hex64(uint64_t value) {
    static const char hex_chars[] = "0123456789ABCDEF";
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
