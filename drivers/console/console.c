#include "console.h"
#include "../gpu/font.h"
#include "../gpu/framebuffer.h"
#include "../serial/uart16550.h"

#define CONSOLE_MARGIN_X 16ULL
#define CONSOLE_MARGIN_Y 16ULL

enum console_ansi_state {
    ANSI_NONE = 0,
    ANSI_ESC = 1,
    ANSI_CSI = 2
};

static uint64_t cursor_col = 0;
static uint64_t cursor_row = 0;
static uint64_t max_cols = 0;
static uint64_t max_rows = 0;
static uint32_t fg_color = 0xFFFFFFFFU;
static uint32_t default_fg_color = 0xFFFFFFFFU;
static uint32_t bg_color = 0xFF000000U;
static int fb_active = 0;
static enum console_ansi_state ansi_state = ANSI_NONE;
static char ansi_buf[32];
static size_t ansi_len = 0;

static void __attribute__((no_caller_saved_registers)) console_newline(void) {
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

static void __attribute__((no_caller_saved_registers)) console_color_from_256(unsigned int idx, uint8_t *red, uint8_t *green, uint8_t *blue) {
    static const uint8_t base_colors[16][3] = {
        {0, 0, 0}, {205, 0, 0}, {0, 205, 0}, {205, 205, 0},
        {0, 0, 238}, {205, 0, 205}, {0, 205, 205}, {229, 229, 229},
        {127, 127, 127}, {255, 0, 0}, {0, 255, 0}, {255, 255, 0},
        {92, 92, 255}, {255, 0, 255}, {0, 255, 255}, {255, 255, 255}
    };
    if (idx < 16U) {
        *red = base_colors[idx][0];
        *green = base_colors[idx][1];
        *blue = base_colors[idx][2];
        return;
    }
    if (idx < 232U) {
        unsigned int n = idx - 16U;
        unsigned int ri = n / 36U;
        unsigned int gi = (n / 6U) % 6U;
        unsigned int bi = n % 6U;
        *red = (uint8_t)(ri ? (ri * 40U + 55U) : 0U);
        *green = (uint8_t)(gi ? (gi * 40U + 55U) : 0U);
        *blue = (uint8_t)(bi ? (bi * 40U + 55U) : 0U);
        return;
    }
    if (idx < 256U) {
        uint8_t level = (uint8_t)(8U + (idx - 232U) * 10U);
        *red = level;
        *green = level;
        *blue = level;
        return;
    }
    *red = 230;
    *green = 237;
    *blue = 243;
}

static void __attribute__((no_caller_saved_registers)) console_apply_sgr(const char *seq, size_t len) {
    unsigned int params[8];
    size_t count = 0;
    unsigned int cur = 0;
    int have = 0;

    for (size_t i = 0; i <= len; i++) {
        if (i == len || seq[i] == ';') {
            if (count < 8U) {
                params[count++] = have ? cur : 0U;
            }
            cur = 0;
            have = 0;
        } else if (seq[i] >= '0' && seq[i] <= '9') {
            cur = (cur * 10U) + (unsigned int)(seq[i] - '0');
            have = 1;
        }
    }

    if (count == 0U) {
        fg_color = default_fg_color;
        return;
    }

    for (size_t i = 0; i < count; i++) {
        if (params[i] == 0U || params[i] == 39U) {
            fg_color = default_fg_color;
        } else if (params[i] == 38U && i + 1U < count && params[i + 1U] == 2U && i + 4U < count) {
            framebuffer_store_packed_rgb((uint8_t)params[i + 2U],
                                         (uint8_t)params[i + 3U],
                                         (uint8_t)params[i + 4U],
                                         &fg_color);
            i += 4U;
        } else if (params[i] == 38U && i + 1U < count && params[i + 1U] == 5U && i + 2U < count) {
            uint8_t red = 0;
            uint8_t green = 0;
            uint8_t blue = 0;
            console_color_from_256(params[i + 2U], &red, &green, &blue);
            framebuffer_store_packed_rgb(red, green, blue, &fg_color);
            i += 2U;
        }
    }
}

static void __attribute__((no_caller_saved_registers)) console_draw_char(char c) {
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
        fg_color = framebuffer_pack_rgb((uint8_t)((fg_rgb >> 16) & 0xFFU),
                                        (uint8_t)((fg_rgb >> 8) & 0xFFU),
                                        (uint8_t)(fg_rgb & 0xFFU));
    }
    default_fg_color = fg_color;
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
    if (max_cols > 0 && cursor_col >= max_cols) {
        cursor_col = max_cols - 1;
    }
    if (max_rows > 0 && cursor_row >= max_rows) {
        cursor_row = max_rows - 1;
    }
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
    if (fb.ready && fb.width > (CONSOLE_MARGIN_X * 2) && fb.height > (CONSOLE_MARGIN_Y * 2)) {
        fb_active = 1;
        max_cols = (fb.width - (CONSOLE_MARGIN_X * 2)) / FONT_GLYPH_WIDTH;
        max_rows = (fb.height - (CONSOLE_MARGIN_Y * 2)) / FONT_GLYPH_HEIGHT;
        if (cursor_col >= max_cols) {
            cursor_col = 0;
        }
        if (cursor_row >= max_rows) {
            cursor_row = max_rows > 0 ? max_rows - 1 : 0;
        }
    } else {
        fb_active = 0;
    }
}

void __attribute__((no_caller_saved_registers)) console_putc(char c) {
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
