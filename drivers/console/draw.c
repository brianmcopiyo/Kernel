#include "internal.h"

void console_draw_glyph_clipped(int32_t gx, int32_t gy, int32_t gw, int32_t gh, int32_t vx, int32_t vy, int32_t vw,
                                int32_t vh, uint32_t fg, uint32_t bg, const uint8_t *rows, int32_t row_count) {
    int32_t cx0;
    int32_t cy0;
    int32_t cx1;
    int32_t cy1;
    int32_t r;
    int32_t vpx0 = vx;
    int32_t vpy0 = vy;
    int32_t vpx1 = vx + vw;
    int32_t vpy1 = vy + vh;
    if (view_bound) {
        vpx0 = clip_i32_max(vx, (int32_t)view_x);
        vpy0 = clip_i32_max(vy, (int32_t)view_y);
        vpx1 = clip_i32_min(vx + vw, (int32_t)(view_x + view_w));
        vpy1 = clip_i32_min(vy + vh, (int32_t)(view_y + view_h));
    }
    cx0 = clip_i32_max(gx, vpx0);
    cy0 = clip_i32_max(gy, vpy0);
    cx1 = clip_i32_min(gx + gw, vpx1);
    cy1 = clip_i32_min(gy + gh, vpy1);
    (void)gh;
    if (cx1 <= cx0 || cy1 <= cy0 || !rows) {
        return;
    }
    for (r = 0; r < row_count && (gy + r) < cy1; r++) {
        int32_t py = gy + r;
        int32_t c;
        uint8_t bits;
        if (py < cy0) {
            continue;
        }
        bits = rows[r];
        for (c = 0; c < gw && (gx + c) < cx1; c++) {
            int32_t px = gx + c;
            uint32_t col;
            if (px < cx0) {
                continue;
            }
            col = (bits & (uint8_t)(0x80u >> c)) ? fg : bg;
            console_put_pixel_guarded(px, py, col, vpx0, vpy0, vpx1 - vpx0, vpy1 - vpy0);
        }
    }
}

void console_replay_clipped(uint64_t x, uint64_t y, uint64_t w, uint64_t h) {
    uint64_t row;
    uint64_t col;
    uint64_t rows;
    uint64_t cols;
    int32_t clip_x;
    int32_t clip_y;
    int32_t clip_w;
    int32_t clip_h;
    int32_t vpx;
    int32_t vpy;
    int32_t vpw;
    int32_t vph;
    if (!fb_active || !fb_output_enabled || !view_bound || w == 0ULL || h == 0ULL) {
        return;
    }
    vpx = (int32_t)view_x;
    vpy = (int32_t)view_y;
    vpw = (int32_t)view_w;
    vph = (int32_t)view_h;
    if (vpw <= 8 || vph <= 8) {
        return;
    }
    clip_x = clip_i32_max((int32_t)x, vpx);
    clip_y = clip_i32_max((int32_t)y, vpy);
    clip_w = clip_i32_min((int32_t)(x + w), vpx + vpw) - clip_x;
    clip_h = clip_i32_min((int32_t)(y + h), vpy + vph) - clip_y;
    if (clip_w <= 0 || clip_h <= 0) {
        return;
    }
    rows = keep_used < max_rows ? keep_used : max_rows;
    cols = max_cols < CONSOLE_KEEP_COLS ? max_cols : CONSOLE_KEEP_COLS;
    for (row = 0ULL; row < rows; row++) {
        for (col = 0ULL; col < cols; col++) {
            uint8_t ch;
            if (!console_cell_in_viewport(col, row)) {
                continue;
            }
            if (glyph_cell_occluded((int32_t)font_cell_x(col), (int32_t)font_cell_y(row),
                                    (int32_t)(font_cell_x(col) + font_char_advance()),
                                    (int32_t)(font_cell_y(row) + font_line_leading()))) {
                continue;
            }
            ch = console_buf_cell_or_space((int32_t)col, (int32_t)row);
            console_draw_cell_in_viewport((int32_t)col, (int32_t)row, ch, fg_color, bg_color, clip_x, clip_y, clip_w,
                                          clip_h);
        }
    }
    console_draw_text_cursor((int32_t)cursor_col, (int32_t)cursor_row, fg_color, clip_x, clip_y, clip_w, clip_h);
}

void console_replay_viewport(void) {
    uint64_t row;
    uint64_t col;
    uint64_t rows;
    uint64_t cols;
    int32_t vpx;
    int32_t vpy;
    int32_t vpw;
    int32_t vph;
    if (!fb_active || !fb_output_enabled || !view_bound) {
        return;
    }
    vpx = (int32_t)view_x;
    vpy = (int32_t)view_y;
    vpw = (int32_t)view_w;
    vph = (int32_t)view_h;
    if (vpw <= 8 || vph <= 8) {
        return;
    }
    rows = keep_used < max_rows ? keep_used : max_rows;
    cols = max_cols < CONSOLE_KEEP_COLS ? max_cols : CONSOLE_KEEP_COLS;
    if (glyph_before != 0) {
        glyph_before();
    }
    for (row = 0ULL; row < rows; row++) {
        for (col = 0ULL; col < cols; col++) {
            uint8_t ch;
            if (!console_cell_in_viewport(col, row)) {
                continue;
            }
            if (glyph_cell_occluded((int32_t)font_cell_x(col), (int32_t)font_cell_y(row),
                                    (int32_t)(font_cell_x(col) + font_char_advance()),
                                    (int32_t)(font_cell_y(row) + font_line_leading()))) {
                continue;
            }
            ch = console_buf_cell_or_space((int32_t)col, (int32_t)row);
            console_draw_cell_in_viewport((int32_t)col, (int32_t)row, ch, fg_color, bg_color, vpx, vpy, vpw, vph);
        }
    }
    console_draw_text_cursor((int32_t)cursor_col, (int32_t)cursor_row, fg_color, vpx, vpy, vpw, vph);
    if (glyph_after != 0) {
        glyph_after();
    }
}

void __attribute__((no_caller_saved_registers)) console_draw_char(char c) {
    if (!fb_active || !fb_output_enabled) {
        return;
    }

    if (c == '\n') {
        if (glyph_before != 0) {
            glyph_before();
        }
        console_newline();
        if (glyph_after != 0) {
            glyph_after();
        }
        return;
    }

    if (c == '\r') {
        cursor_col = 0;
        return;
    }

    if (c == '\b') {
        if (cursor_col > 0) {
            cursor_col--;
            if (glyph_before != 0) {
                glyph_before();
            }
            if (console_cell_in_viewport(cursor_col, cursor_row) && view_bound) {
                console_draw_cell_in_viewport((int32_t)cursor_col, (int32_t)cursor_row, (uint8_t)' ', fg_color, bg_color,
                                              (int32_t)view_x, (int32_t)view_y, (int32_t)view_w, (int32_t)view_h);
            } else if (console_cell_in_viewport(cursor_col, cursor_row)) {
                font_draw_glyph(font_cell_x(cursor_col), font_cell_y(cursor_row), ' ', fg_color, bg_color);
            }
            console_keep_store(cursor_col, cursor_row, ' ');
            console_mark_cell(cursor_col, cursor_row);
            if (glyph_after != 0) {
                glyph_after();
            }
        }
        return;
    }

    if (cursor_col >= max_cols) {
        console_newline();
    }
    console_clamp_cursor();

    if (glyph_before != 0) {
        glyph_before();
    }
    if (console_cell_in_viewport(cursor_col, cursor_row)) {
        if (view_bound) {
            console_draw_cell_in_viewport((int32_t)cursor_col, (int32_t)cursor_row, (uint8_t)c, fg_color, bg_color,
                                          (int32_t)view_x, (int32_t)view_y, (int32_t)view_w, (int32_t)view_h);
        } else {
            font_draw_glyph(font_cell_x(cursor_col), font_cell_y(cursor_row), c, fg_color, bg_color);
        }
    }
    console_keep_store(cursor_col, cursor_row, c);
    console_mark_cell(cursor_col, cursor_row);
    if (glyph_after != 0) {
        glyph_after();
    }
    cursor_col++;
    console_clamp_cursor();
}
