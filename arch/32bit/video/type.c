#include "internal.h"


uint32_t gpu32_active(void) {
    return gpu32_st.active;
}

uint32_t gpu32_commands(void) {
    return gpu32_st.commands;
}

uint32_t gpu32_cursor_row(void) {
    return gpu32_st.cursor_row;
}

uint32_t gpu32_cursor_col(void) {
    return gpu32_st.cursor_col;
}

uint32_t gpu32_scroll(void) {
    return gpu32_st.scroll;
}

uint32_t gpu32_color(void) {
    return gpu32_st.color;
}

int gpu32_set_cursor(uint32_t row, uint32_t col) {
    if (!fb32_priv_ok()) {
        return -1;
    }
    if (row >= 50U || col >= 160U) {
        fb32_last_status = FB32_STATUS_RANGE;
        return -1;
    }
    gpu32_st.cursor_row = row;
    gpu32_st.cursor_col = col;
    if (row > 24U && gpu32_st.scroll < 0xFFFFFFFFU) {
        gpu32_st.scroll = gpu32_st.scroll + 1U;
    }
    fb32_last_status = FB32_STATUS_OK;
    return 0;
}

int gpu32_set_color(uint32_t color) {
    if (!fb32_priv_ok()) {
        return -1;
    }
    gpu32_st.color = color;
    fb32_last_status = FB32_STATUS_OK;
    return 0;
}

int gpu32_note_command(void) {
    gpu32_st.commands = gpu32_st.commands + 1U;
    return 0;
}

const struct gpu32_state *gpu32_get(void) {
    return &gpu32_st;
}

uint32_t type32_glyph_w(void) {
    return type32_m.glyph_w;
}

uint32_t type32_glyph_h(void) {
    return type32_m.glyph_h;
}

uint32_t type32_char_gap(void) {
    return type32_m.char_gap;
}

uint32_t type32_word_gap(void) {
    return type32_m.word_gap;
}

uint32_t type32_line_leading(void) {
    return type32_m.line_leading;
}

uint32_t type32_char_adv(void) {
    return type32_m.char_adv;
}

uint32_t type32_margin_x(void) {
    return type32_m.margin_x;
}

uint32_t type32_margin_y(void) {
    return type32_m.margin_y;
}

uint32_t type32_wrap_x(void) {
    return type32_m.wrap_x;
}

uint32_t type32_wrap_y(void) {
    return type32_m.wrap_y;
}

int type32_set_glyph(uint32_t width, uint32_t height) {
    if (!fb32_priv_ok()) {
        return -1;
    }
    if (width == 0U || height == 0U || width > FB32_GLYPH_COLS || height > FB32_GLYPH_ROWS) {
        fb32_last_status = FB32_STATUS_RANGE;
        return -1;
    }
    type32_m.glyph_w = width;
    type32_m.glyph_h = height;
    if (type32_m.line_leading < height) {
        type32_m.line_leading = height;
    }
    type32_recompute();
    fb32_last_status = FB32_STATUS_OK;
    return 0;
}

int type32_set_spacing(uint32_t char_gap, uint32_t word_gap, uint32_t line_leading) {
    if (!fb32_priv_ok()) {
        return -1;
    }
    if (line_leading < type32_m.glyph_h || word_gap <= char_gap) {
        fb32_last_status = FB32_STATUS_RANGE;
        return -1;
    }
    type32_m.char_gap = char_gap;
    type32_m.word_gap = word_gap;
    type32_m.line_leading = line_leading;
    type32_recompute();
    fb32_last_status = FB32_STATUS_OK;
    return 0;
}

int type32_set_margins(uint32_t margin_x, uint32_t margin_y, uint32_t wrap_x, uint32_t wrap_y) {
    if (!fb32_priv_ok()) {
        return -1;
    }
    if (wrap_x <= margin_x || wrap_y <= margin_y || wrap_x > fb32_surf.width || wrap_y > fb32_surf.height) {
        fb32_last_status = FB32_STATUS_RANGE;
        return -1;
    }
    type32_m.margin_x = margin_x;
    type32_m.margin_y = margin_y;
    type32_m.wrap_x = wrap_x;
    type32_m.wrap_y = wrap_y;
    fb32_last_status = FB32_STATUS_OK;
    return 0;
}

int type32_set_colors(uint32_t fg, uint32_t bg) {
    if (!fb32_priv_ok()) {
        return -1;
    }
    type32_m.fg = fg;
    type32_m.bg = bg;
    fb32_last_status = FB32_STATUS_OK;
    return 0;
}

int type32_plot_char(uint32_t col, uint32_t row, const uint8_t *rows) {
    uint32_t x;
    uint32_t y;
    if (!fb32_priv_ok()) {
        return -1;
    }
    x = type32_m.margin_x + col * type32_m.char_adv;
    y = type32_m.margin_y + row * type32_m.line_leading;
    {
        uint32_t cell_w = type32_m.char_adv;
        uint32_t cell_h = type32_m.line_leading;
        if (cell_w < type32_m.glyph_w) {
            cell_w = type32_m.glyph_w;
        }
        if (cell_h < type32_m.glyph_h) {
            cell_h = type32_m.glyph_h;
        }
        if (x + cell_w > type32_m.wrap_x || y + cell_h > type32_m.wrap_y) {
            fb32_last_status = FB32_STATUS_CLIP;
            fb32_surf.faults = fb32_surf.faults + 1U;
            return -1;
        }
    }
    return fb32_draw_glyph(x, y, rows ? rows : fb32_glyph_A, type32_m.fg, type32_m.bg);
}

const struct type32_metrics *type32_get(void) {
    return &type32_m;
}

int fb32_self_test(void) {
    uint32_t off;
    fb32_init();
    priv32_enter_kernel();
    if (fb32_set_mode(640U, 480U, FB32_FMT_XRGB8888) != 0 || fb32_pitch() != 2560U) {
        return -1;
    }
    off = fb32_pixel_offset(2U, 1U);
    if (off != (1U * 2560U + 2U * 4U)) {
        return -1;
    }
    if (fb32_set_clip(10U, 10U, 100U, 100U) != 0) {
        return -1;
    }
    if (fb32_fill(10U, 10U, 20U, 20U, 0xFF00FFU) != 0 || fb32_fills() == 0U) {
        return -1;
    }
    if (fb32_fill(0U, 0U, 5U, 5U, 0U) == 0) {
        return -1;
    }
    if (fb32_blit(20U, 20U, 30U, 30U, 8U, 8U) != 0 || fb32_blits() == 0U) {
        return -1;
    }
    if (type32_set_spacing(TYPE32_GAP_DEFAULT, TYPE32_WORD_DEFAULT, TYPE32_LEAD_DEFAULT) != 0 ||
        type32_char_adv() != (FB32_GLYPH_COLS + TYPE32_GAP_DEFAULT)) {
        return -1;
    }
    if (type32_set_margins(10U, 10U, 100U, 100U) != 0) {
        return -1;
    }
    if (type32_plot_char(0U, 0U, fb32_glyph_A) != 0 || fb32_glyphs() == 0U) {
        return -1;
    }
    if (gpu32_set_cursor(1U, 2U) != 0 || gpu32_commands() == 0U) {
        return -1;
    }
    if (drv32_count() > DRV32_SLOT_CAP) {
        return -1;
    }
    return 0;
}
