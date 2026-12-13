#include "internal.h"

uint64_t cursor_col = 0;
uint64_t cursor_row = 0;
uint64_t max_cols = 0;
uint64_t max_rows = 0;
uint32_t fg_color = 0xFFFFFFFFU;
uint32_t default_fg_color = 0xFFFFFFFFU;
uint32_t bg_color = 0xFF000000U;
int fb_active = 0;
int fb_output_enabled = 1;
int view_bound = 0;
uint64_t view_x = 0;
uint64_t view_y = 0;
uint64_t view_w = 0;
uint64_t view_h = 0;
void (*char_sink)(char c) = 0;
void (*glyph_before)(void) = 0;
void (*glyph_after)(void) = 0;
void (*damage_hook)(uint64_t x, uint64_t y, uint64_t w, uint64_t h) = 0;

#define CONSOLE_KEEP_ROWS 64U
#define CONSOLE_KEEP_COLS 128U
char keep_buf[CONSOLE_KEEP_ROWS][CONSOLE_KEEP_COLS];
uint64_t keep_used;
uint64_t keep_col;
uint64_t keep_row;
enum console_ansi_state ansi_state = ANSI_NONE;
char ansi_buf[32];
size_t ansi_len = 0;

void __attribute__((no_caller_saved_registers)) console_keep_clear(void) {
    uint32_t r;
    uint32_t c;
    for (r = 0U; r < CONSOLE_KEEP_ROWS; r++) {
        for (c = 0U; c < CONSOLE_KEEP_COLS; c++) {
            keep_buf[r][c] = 0;
        }
    }
    keep_used = 0ULL;
    keep_col = 0ULL;
    keep_row = 0ULL;
}

void __attribute__((no_caller_saved_registers)) console_keep_store(uint64_t col, uint64_t row, char ch) {
    if (row >= CONSOLE_KEEP_ROWS || col >= CONSOLE_KEEP_COLS) {
        return;
    }
    keep_buf[row][col] = ch;
    keep_col = col;
    keep_row = row;
    if (row + 1ULL > keep_used) {
        keep_used = row + 1ULL;
    }
}

void __attribute__((no_caller_saved_registers)) console_keep_scroll(void) {
    uint32_t r;
    uint32_t c;
    if (keep_used == 0ULL) {
        return;
    }
    for (r = 0U; r + 1U < CONSOLE_KEEP_ROWS; r++) {
        for (c = 0U; c < CONSOLE_KEEP_COLS; c++) {
            keep_buf[r][c] = keep_buf[r + 1U][c];
        }
    }
    for (c = 0U; c < CONSOLE_KEEP_COLS; c++) {
        keep_buf[CONSOLE_KEEP_ROWS - 1U][c] = 0;
    }
    if (keep_used > 0ULL) {
        keep_used = keep_used - 1ULL;
    }
    if (keep_row > 0ULL) {
        keep_row = keep_row - 1ULL;
    }
}

void console_recompute_grid(const struct framebuffer_info *fb) {
    uint64_t mx = font_margin_x();
    uint64_t my = font_margin_y();
    uint64_t mr = font_margin_right();
    uint64_t mb = font_margin_bottom();
    uint64_t adv = font_char_advance();
    uint64_t lead = font_line_leading();
    if (!fb || !fb->ready || adv == 0ULL || lead == 0ULL) {
        fb_active = 0;
        max_cols = 0;
        max_rows = 0;
        return;
    }
    if (fb->width <= mx + mr || fb->height <= my + mb) {
        fb_active = 0;
        max_cols = 0;
        max_rows = 0;
        return;
    }
    fb_active = 1;
    max_cols = (fb->width - mx - mr) / adv;
    max_rows = (fb->height - my - mb) / lead;
    if (max_cols > (uint64_t)TERMOUT_MAX_COLS) {
        max_cols = (uint64_t)TERMOUT_MAX_COLS;
    }
    if (max_rows > (uint64_t)TERMOUT_MAX_ROWS) {
        max_rows = (uint64_t)TERMOUT_MAX_ROWS;
    }
}

void __attribute__((no_caller_saved_registers)) console_scroll_viewport_guarded(void) {
    struct framebuffer_info fb = framebuffer_get_info();
    uint64_t lead = font_line_leading();
    int32_t inner_x;
    int32_t inner_y;
    int32_t inner_w;
    int32_t inner_h;
    int32_t step_h;
    int32_t row_y;
    int32_t clear_y;
    int32_t py;
    int32_t px;
    if (!view_bound || !fb.ready || fb.bpp != 32) {
        return;
    }
    if (lead == 0ULL) {
        lead = 14ULL;
    }
    if (view_w <= 16ULL || view_h <= 28ULL || view_h <= lead) {
        return;
    }
    if ((int32_t)view_x < 0 || (int32_t)view_y < 0) {
        return;
    }
    if (view_x + view_w > fb.width || view_y + view_h > fb.height) {
        return;
    }
    step_h = (int32_t)lead;
    inner_x = (int32_t)view_x + 4;
    inner_y = (int32_t)view_y + 4;
    inner_w = (int32_t)view_w - 8;
    inner_h = (int32_t)view_h - 8;
    if (inner_w <= 0 || inner_h <= step_h || (inner_h / step_h) < 1) {
        return;
    }
    if (inner_x < (int32_t)view_x || inner_y < (int32_t)view_y ||
        inner_x + inner_w > (int32_t)(view_x + view_w) || inner_y + inner_h > (int32_t)(view_y + view_h)) {
        return;
    }
    if (glyph_before != 0) {
        glyph_before();
    }
    for (row_y = inner_y; row_y + step_h < inner_y + inner_h; row_y += step_h) {
        for (py = 0; py < step_h; py++) {
            for (px = 0; px < inner_w; px++) {
                int32_t dx = inner_x + px;
                int32_t dy = row_y + py;
                uint32_t pix;
                if (glyph_pixel_occluded(dx, dy)) {
                    continue;
                }
                pix = framebuffer_get_pixel((uint64_t)dx, (uint64_t)(dy + step_h));
                framebuffer_put_pixel((uint64_t)dx, (uint64_t)dy, pix);
            }
        }
    }
    clear_y = inner_y + ((inner_h / step_h) - 1) * step_h;
    if (clear_y < inner_y) {
        clear_y = inner_y + inner_h - step_h;
    }
    if (clear_y >= inner_y && clear_y + step_h <= inner_y + inner_h) {
        for (py = 0; py < step_h; py++) {
            for (px = 0; px < inner_w; px++) {
                int32_t dx = inner_x + px;
                int32_t dy = clear_y + py;
                if (glyph_pixel_occluded(dx, dy)) {
                    continue;
                }
                framebuffer_put_pixel((uint64_t)dx, (uint64_t)dy, bg_color);
            }
        }
    }
    console_keep_scroll();
    if (glyph_after != 0) {
        glyph_after();
    }
    if (damage_hook != 0) {
        damage_hook(view_x, view_y, view_w, view_h);
    }
}

void __attribute__((no_caller_saved_registers)) console_newline(void) {
    cursor_col = 0;
    cursor_row++;
    if (fb_active && max_rows > 0 && cursor_row >= max_rows) {
        struct framebuffer_info fb = framebuffer_get_info();
        uint64_t lead = font_line_leading();
        uint64_t row_bytes;
        uint8_t *base = (uint8_t *)fb.address;
        uint64_t total_rows_px = fb.height;
        if (lead != 0ULL && fb.pitch > (~0ULL / lead)) {
            cursor_row = max_rows - 1;
            return;
        }
        row_bytes = fb.pitch * lead;
        if (view_bound && view_h > lead && fb.bpp == 32 && view_w > 16ULL && view_h > 28ULL) {
            console_scroll_viewport_guarded();
        } else if (total_rows_px > lead) {
            uint64_t copy_bytes;
            uint64_t mx;
            uint64_t mr;
            uint64_t clear_w;
            uint64_t i;
            if (fb.pitch != 0ULL && (total_rows_px - lead) > (~0ULL / fb.pitch)) {
                cursor_row = max_rows - 1;
                return;
            }
            copy_bytes = (total_rows_px - lead) * fb.pitch;
            mx = font_margin_x();
            mr = font_margin_right();
            clear_w = fb.width;
            if (glyph_before != 0) {
                glyph_before();
            }
            for (i = 0; i < copy_bytes; i++) {
                base[i] = base[i + row_bytes];
            }
            if (fb.width > mx + mr) {
                clear_w = fb.width - mx - mr;
            }
            framebuffer_fill_rect(mx, fb.height - lead, clear_w, lead, bg_color);
            console_keep_scroll();
            if (glyph_after != 0) {
                glyph_after();
            }
        }
        cursor_row = max_rows - 1;
        console_clamp_cursor();
    }
}

void __attribute__((no_caller_saved_registers)) console_color_from_256(unsigned int idx, uint8_t *red, uint8_t *green, uint8_t *blue) {
    const uint8_t base_colors[16][3] = {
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

void __attribute__((no_caller_saved_registers)) console_apply_sgr(const char *seq, size_t len) {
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
