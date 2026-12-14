#include "internal.h"

void term_compute_viewport_metrics(term_rect_t vp, int32_t raw_col, int32_t raw_row, term_viewport_metrics_t *out) {
    int32_t avail_w;
    int32_t avail_h;
    int32_t vcols;
    int32_t vrows;
    if (!out) {
        return;
    }
    avail_w = vp.w > 0 ? vp.w : 0;
    avail_h = vp.h > 0 ? vp.h : 0;
    vcols = avail_w / 8;
    vrows = avail_h / 14;
    if (vcols > TERMOUT_MAX_COLS) {
        vcols = TERMOUT_MAX_COLS;
    }
    if (vrows > TERMOUT_MAX_ROWS) {
        vrows = TERMOUT_MAX_ROWS;
    }
    out->visible_cols = vcols > 0 ? vcols : 0;
    out->visible_rows = vrows > 0 ? vrows : 0;
    if (out->visible_cols > 0) {
        out->col = raw_col < 0 ? 0 : (raw_col >= out->visible_cols ? out->visible_cols - 1 : raw_col);
    } else {
        out->col = 0;
    }
    if (out->visible_rows > 0) {
        out->row = raw_row < 0 ? 0 : (raw_row >= out->visible_rows ? out->visible_rows - 1 : raw_row);
    } else {
        out->row = 0;
    }
}

void console_set_framebuffer_output(int enabled) {
    fb_output_enabled = enabled ? 1 : 0;
}

int console_framebuffer_output(void) {
    return fb_output_enabled;
}

void console_set_char_sink(void (*fn)(char c)) {
    char_sink = fn;
}

void console_set_glyph_hooks(void (*before)(void), void (*after)(void)) {
    glyph_before = before;
    glyph_after = after;
}

void console_set_damage_hook(void (*fn)(uint64_t x, uint64_t y, uint64_t w, uint64_t h)) {
    damage_hook = fn;
}

void console_get_viewport(uint64_t *x, uint64_t *y, uint64_t *w, uint64_t *h) {
    if (x) {
        *x = view_x;
    }
    if (y) {
        *y = view_y;
    }
    if (w) {
        *w = view_w;
    }
    if (h) {
        *h = view_h;
    }
}

void __attribute__((no_caller_saved_registers)) console_mark_cell(uint64_t col, uint64_t row) {
    uint64_t adv;
    uint64_t lead;
    if (damage_hook == 0) {
        return;
    }
    adv = font_char_advance();
    lead = font_line_leading();
    if (adv == 0ULL) {
        adv = 8ULL;
    }
    if (lead == 0ULL) {
        lead = 8ULL;
    }
    damage_hook(font_cell_x(col), font_cell_y(row), adv, lead);
}

void console_set_palette(uint32_t fg_rgb, uint32_t bg_rgb) {
    fg_color = framebuffer_pack_rgb((uint8_t)((fg_rgb >> 16) & 0xFFU),
                                    (uint8_t)((fg_rgb >> 8) & 0xFFU),
                                    (uint8_t)(fg_rgb & 0xFFU));
    bg_color = framebuffer_pack_rgb((uint8_t)((bg_rgb >> 16) & 0xFFU),
                                    (uint8_t)((bg_rgb >> 8) & 0xFFU),
                                    (uint8_t)(bg_rgb & 0xFFU));
    default_fg_color = fg_color;
}

void console_clear_viewport(void) {
    view_bound = 0;
    view_x = 0ULL;
    view_y = 0ULL;
    view_w = 0ULL;
    view_h = 0ULL;
}

void __attribute__((no_caller_saved_registers)) console_clamp_cursor(void) {
    if (max_cols > 0ULL && cursor_col >= max_cols) {
        cursor_col = max_cols - 1ULL;
    }
    if (max_rows > 0ULL && cursor_row >= max_rows) {
        cursor_row = max_rows - 1ULL;
    }
    if (max_cols == 0ULL) {
        cursor_col = 0ULL;
    }
    if (max_rows == 0ULL) {
        cursor_row = 0ULL;
    }
}

int __attribute__((no_caller_saved_registers)) console_cell_in_viewport(uint64_t col, uint64_t row) {
    uint64_t gx;
    uint64_t gy;
    uint64_t adv;
    uint64_t lead;
    if (!view_bound) {
        return 1;
    }
    adv = font_char_advance();
    lead = font_line_leading();
    if (adv == 0ULL) {
        adv = 8ULL;
    }
    if (lead == 0ULL) {
        lead = 14ULL;
    }
    gx = font_cell_x(col);
    gy = font_cell_y(row);
    if (gx < view_x || gy < view_y) {
        return 0;
    }
    if (gx + adv > view_x + view_w || gy + lead > view_y + view_h) {
        return 0;
    }
    return 1;
}

void console_set_viewport(uint64_t x, uint64_t y, uint64_t w, uint64_t h) {
    struct framebuffer_info fb = framebuffer_get_info();
    uint64_t right;
    uint64_t bottom;
    if (!fb.ready || w == 0ULL || h == 0ULL) {
        console_clear_viewport();
        return;
    }
    if (x >= fb.width || y >= fb.height) {
        console_clear_viewport();
        return;
    }
    if (x + w > fb.width) {
        w = fb.width - x;
    }
    if (y + h > fb.height) {
        h = fb.height - y;
    }
    if (view_bound && view_x == x && view_y == y && view_w == w && view_h == h) {
        console_clamp_cursor();
        return;
    }
    view_bound = 1;
    view_x = x;
    view_y = y;
    view_w = w;
    view_h = h;
    right = (x + w < fb.width) ? (fb.width - (x + w)) : 0ULL;
    bottom = (y + h < fb.height) ? (fb.height - (y + h)) : 0ULL;
    (void)font_set_margins(x, y, right, bottom);
    console_recompute_grid(&fb);
    {
        term_rect_t vp;
        term_viewport_metrics_t metrics;
        vp.x = (int32_t)view_x;
        vp.y = (int32_t)view_y;
        vp.w = (int32_t)view_w;
        vp.h = (int32_t)view_h;
        term_compute_viewport_metrics(vp, (int32_t)cursor_col, (int32_t)cursor_row, &metrics);
        if (metrics.visible_cols > 0) {
            max_cols = (uint64_t)metrics.visible_cols;
        }
        if (metrics.visible_rows > 0) {
            max_rows = (uint64_t)metrics.visible_rows;
        }
        if (max_cols > (uint64_t)TERMOUT_MAX_COLS) {
            max_cols = (uint64_t)TERMOUT_MAX_COLS;
        }
        if (max_rows > (uint64_t)TERMOUT_MAX_ROWS) {
            max_rows = (uint64_t)TERMOUT_MAX_ROWS;
        }
    }
    if (keep_used > 0ULL) {
        cursor_col = keep_col;
        cursor_row = keep_row;
    } else {
        cursor_col = 0ULL;
        cursor_row = 0ULL;
    }
    console_clamp_cursor();
}

#define TERMINAL_WINDOW_ID 0

int (*glyph_occlude)(int32_t win_id, int32_t x0, int32_t y0, int32_t x1, int32_t y1) = 0;

void console_set_glyph_occlude(int (*fn)(int32_t win_id, int32_t x0, int32_t y0, int32_t x1, int32_t y1)) {
    glyph_occlude = fn;
}

int32_t __attribute__((no_caller_saved_registers)) clip_i32_min(int32_t a, int32_t b) {
    return a < b ? a : b;
}

int32_t __attribute__((no_caller_saved_registers)) clip_i32_max(int32_t a, int32_t b) {
    return a > b ? a : b;
}

int __attribute__((no_caller_saved_registers)) glyph_pixel_occluded(int32_t px, int32_t py) {
    if (!glyph_occlude) {
        return 0;
    }
    return glyph_occlude(TERMINAL_WINDOW_ID, px, py, px + 1, py + 1);
}

int __attribute__((no_caller_saved_registers)) glyph_cell_occluded(int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
    if (!glyph_occlude) {
        return 0;
    }
    return glyph_occlude(TERMINAL_WINDOW_ID, x0, y0, x1, y1);
}

void __attribute__((no_caller_saved_registers)) console_put_pixel_guarded(int32_t px, int32_t py, uint32_t color, int32_t vx, int32_t vy, int32_t vw,
                                      int32_t vh) {
    if (vw <= 0 || vh <= 0) {
        return;
    }
    if (px < vx || px >= vx + vw || py < vy || py >= vy + vh) {
        return;
    }
    if (view_bound) {
        if (px < (int32_t)view_x || px >= (int32_t)(view_x + view_w) || py < (int32_t)view_y ||
            py >= (int32_t)(view_y + view_h)) {
            return;
        }
    }
    if (glyph_pixel_occluded(px, py)) {
        return;
    }
    framebuffer_put_pixel((uint64_t)px, (uint64_t)py, color);
}

uint8_t __attribute__((no_caller_saved_registers)) console_buf_cell_or_space(int32_t col, int32_t row) {
    char ch;
    if (row < 0 || col < 0 || (uint32_t)row >= CONSOLE_KEEP_ROWS || (uint32_t)col >= CONSOLE_KEEP_COLS) {
        return (uint8_t)' ';
    }
    ch = keep_buf[row][col];
    if (ch == 0) {
        ch = ' ';
    }
    return (uint8_t)ch;
}

void console_draw_cell_rect(int32_t col, int32_t row, uint8_t ch, uint32_t fg, uint32_t bg, term_rect_t vp,
                            term_rect_t clip) {
    term_viewport_metrics_t m;
    term_compute_viewport_metrics(vp, col, row, &m);
    if (col < 0 || row < 0 || col >= m.visible_cols || row >= m.visible_rows) {
        return;
    }
    console_draw_cell_in_viewport(col, row, ch, fg, bg, clip.x, clip.y, clip.w, clip.h);
}

void __attribute__((no_caller_saved_registers)) console_draw_cell_in_viewport(int32_t cell_col, int32_t cell_row, uint8_t ch, uint32_t fg, uint32_t bg,
                                          int32_t clip_x, int32_t clip_y, int32_t clip_w, int32_t clip_h) {
    int32_t gx;
    int32_t gy;
    int32_t gw;
    int32_t gh;
    int32_t cell_w;
    int32_t cell_h;
    int32_t r;
    int32_t c;
    const uint8_t *glyph;
    unsigned char uc = ch;
    if (clip_w <= 0 || clip_h <= 0) {
        return;
    }
    cell_w = (int32_t)font_char_advance();
    cell_h = (int32_t)font_line_leading();
    if (cell_w <= 0) {
        cell_w = 8;
    }
    if (cell_h <= 0) {
        cell_h = 14;
    }
    gw = (int32_t)font_glyph_width();
    gh = (int32_t)font_glyph_height();
    if (gw <= 0) {
        gw = 8;
    }
    if (gh <= 0) {
        gh = 8;
    }
    gx = (int32_t)font_cell_x((uint64_t)cell_col);
    gy = (int32_t)font_cell_y((uint64_t)cell_row);
    if (view_bound) {
        if (gx < (int32_t)view_x || gy < (int32_t)view_y || gx + cell_w > (int32_t)(view_x + view_w) ||
            gy + cell_h > (int32_t)(view_y + view_h)) {
            return;
        }
    }
    if (gx + cell_w <= clip_x || gy + cell_h <= clip_y || gx >= clip_x + clip_w || gy >= clip_y + clip_h) {
        return;
    }
    glyph = (uc < 128U) ? font8x8_basic[uc] : font8x8_basic[(unsigned char)'?'];
    for (r = 0; r < cell_h; r++) {
        uint8_t bits = (r < gh && glyph) ? glyph[r] : 0;
        for (c = 0; c < cell_w; c++) {
            uint32_t col = bg;
            if (r < gh && c < gw && glyph && (bits & (uint8_t)(0x80u >> c)) != 0) {
                col = fg;
            }
            console_put_pixel_guarded(gx + c, gy + r, col, clip_x, clip_y, clip_w, clip_h);
        }
    }
}

void __attribute__((no_caller_saved_registers)) console_draw_text_cursor(int32_t cur_col, int32_t cur_row, uint32_t cur_color, int32_t clip_x, int32_t clip_y,
                                     int32_t clip_w, int32_t clip_h) {
    int32_t cell_w;
    int32_t cell_h;
    int32_t cx;
    int32_t cy;
    int32_t dx;
    int32_t dy;
    if (clip_w <= 0 || clip_h <= 0 || cur_col < 0 || cur_row < 0) {
        return;
    }
    if (max_cols > 0ULL && (uint64_t)cur_col >= max_cols) {
        return;
    }
    if (max_rows > 0ULL && (uint64_t)cur_row >= max_rows) {
        return;
    }
    cell_w = (int32_t)font_char_advance();
    cell_h = (int32_t)font_line_leading();
    if (cell_w <= 0) {
        cell_w = 8;
    }
    if (cell_h <= 0) {
        cell_h = 14;
    }
    cx = (int32_t)font_cell_x((uint64_t)cur_col);
    cy = (int32_t)font_cell_y((uint64_t)cur_row) + cell_h - 3;
    if (view_bound) {
        if (cx < (int32_t)view_x || cy < (int32_t)view_y || cx + cell_w > (int32_t)(view_x + view_w) ||
            cy + 2 > (int32_t)(view_y + view_h)) {
            return;
        }
    }
    for (dy = 0; dy < 2; dy++) {
        for (dx = 0; dx < cell_w; dx++) {
            console_put_pixel_guarded(cx + dx, cy + dy, cur_color, clip_x, clip_y, clip_w, clip_h);
        }
    }
}
