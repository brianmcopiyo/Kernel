#include "textmetric.h"
#include "gpu.h"
#include "../drivers/gpu/font.h"
#include "../drivers/gpu/framebuffer.h"

static struct textmetric_state textmetric_cur;

static void textmetric_sync_from_font(void) {
    textmetric_cur.glyph_w = font_glyph_width();
    textmetric_cur.glyph_h = font_glyph_height();
    textmetric_cur.char_gap = font_char_gap();
    textmetric_cur.word_gap = font_word_gap();
    textmetric_cur.line_leading = font_line_leading();
    textmetric_cur.char_adv = font_char_advance();
    textmetric_cur.margin_left = font_margin_x();
    textmetric_cur.margin_top = font_margin_y();
    textmetric_cur.margin_right = font_margin_right();
    textmetric_cur.margin_bottom = font_margin_bottom();
}

void textmetric_init(void) {
    font_layout_init();
    textmetric_sync_from_font();
    textmetric_cur.wrap_width = 0ULL;
    textmetric_cur.wrap_height = 0ULL;
    textmetric_cur.pitch = 0ULL;
    textmetric_cur.bpp = 32ULL;
    textmetric_cur.status = TEXTMETRIC_STATUS_OK;
    textmetric_refresh();
}

void textmetric_refresh(void) {
    struct framebuffer_info fb = framebuffer_get_info();
    const gpu_device_t *gpu;
    textmetric_sync_from_font();
    if (fb.ready) {
        textmetric_cur.pitch = fb.pitch;
        textmetric_cur.bpp = fb.bpp ? (uint64_t)fb.bpp : 32ULL;
        if (fb.width > textmetric_cur.margin_left + textmetric_cur.margin_right) {
            textmetric_cur.wrap_width = fb.width - textmetric_cur.margin_right;
        } else {
            textmetric_cur.wrap_width = fb.width;
        }
        if (fb.height > textmetric_cur.margin_top + textmetric_cur.margin_bottom) {
            textmetric_cur.wrap_height = fb.height - textmetric_cur.margin_bottom;
        } else {
            textmetric_cur.wrap_height = fb.height;
        }
    }
    gpu = gpu_get_device(gpu_active_index());
    if (gpu) {
        if (gpu->pitch != 0U) {
            textmetric_cur.pitch = gpu->pitch;
        }
        if (gpu->bpp != 0U) {
            textmetric_cur.bpp = gpu->bpp;
        }
        if (gpu->width != 0U && textmetric_cur.wrap_width == 0ULL) {
            textmetric_cur.wrap_width = gpu->width;
        }
        if (gpu->height != 0U && textmetric_cur.wrap_height == 0ULL) {
            textmetric_cur.wrap_height = gpu->height;
        }
    }
    if (textmetric_cur.glyph_w == 0ULL || textmetric_cur.glyph_h == 0ULL) {
        textmetric_cur.status = TEXTMETRIC_STATUS_RANGE;
    } else {
        textmetric_cur.status = TEXTMETRIC_STATUS_OK;
    }
}

uint64_t textmetric_glyph_w(void) {
    return textmetric_cur.glyph_w;
}

uint64_t textmetric_glyph_h(void) {
    return textmetric_cur.glyph_h;
}

uint64_t textmetric_char_gap(void) {
    return textmetric_cur.char_gap;
}

uint64_t textmetric_word_gap(void) {
    return textmetric_cur.word_gap;
}

uint64_t textmetric_line_leading(void) {
    return textmetric_cur.line_leading;
}

uint64_t textmetric_char_adv(void) {
    return textmetric_cur.char_adv;
}

uint64_t textmetric_margin_left(void) {
    return textmetric_cur.margin_left;
}

uint64_t textmetric_margin_top(void) {
    return textmetric_cur.margin_top;
}

uint64_t textmetric_margin_right(void) {
    return textmetric_cur.margin_right;
}

uint64_t textmetric_margin_bottom(void) {
    return textmetric_cur.margin_bottom;
}

uint64_t textmetric_wrap_width(void) {
    return textmetric_cur.wrap_width;
}

uint64_t textmetric_wrap_height(void) {
    return textmetric_cur.wrap_height;
}

uint64_t textmetric_pitch(void) {
    return textmetric_cur.pitch;
}

uint64_t textmetric_bpp(void) {
    return textmetric_cur.bpp;
}

uint64_t textmetric_pixel_offset(uint64_t x, uint64_t y) {
    return font_scanline_offset(x, y, textmetric_cur.pitch, textmetric_cur.bpp);
}

uint64_t textmetric_cell_x(uint64_t col) {
    return font_cell_x(col);
}

uint64_t textmetric_cell_y(uint64_t row) {
    return font_cell_y(row);
}

uint32_t textmetric_status(void) {
    return textmetric_cur.status;
}

int textmetric_set_glyph(uint64_t width, uint64_t height) {
    if (font_set_glyph_size(width, height) != 0) {
        textmetric_cur.status = TEXTMETRIC_STATUS_RANGE;
        return -1;
    }
    textmetric_sync_from_font();
    textmetric_cur.status = TEXTMETRIC_STATUS_OK;
    return 0;
}

int textmetric_set_spacing(uint64_t char_gap, uint64_t word_gap, uint64_t line_leading) {
    if (font_set_spacing(char_gap, word_gap, line_leading) != 0) {
        textmetric_cur.status = TEXTMETRIC_STATUS_RANGE;
        return -1;
    }
    textmetric_sync_from_font();
    textmetric_cur.status = TEXTMETRIC_STATUS_OK;
    return 0;
}

int textmetric_set_margins(uint64_t left, uint64_t top, uint64_t right, uint64_t bottom) {
    (void)font_set_margins(left, top, right, bottom);
    textmetric_refresh();
    textmetric_cur.status = TEXTMETRIC_STATUS_OK;
    return 0;
}

int textmetric_set_wrap(uint64_t width, uint64_t height) {
    if (width <= textmetric_cur.margin_left || height <= textmetric_cur.margin_top ||
        width < textmetric_cur.margin_left || height < textmetric_cur.margin_top) {
        textmetric_cur.status = TEXTMETRIC_STATUS_RANGE;
        return -1;
    }
    textmetric_cur.wrap_width = width;
    textmetric_cur.wrap_height = height;
    textmetric_cur.status = TEXTMETRIC_STATUS_OK;
    return 0;
}

const struct textmetric_state *textmetric_get(void) {
    textmetric_refresh();
    return &textmetric_cur;
}

int textmetric_self_test(void) {
    const struct textmetric_state *st;
    uint64_t off;
    textmetric_init();
    if (textmetric_set_glyph(8ULL, 8ULL) != 0) {
        return -1;
    }
    if (textmetric_set_spacing(TEXTMETRIC_GAP_DEFAULT, TEXTMETRIC_WORD_DEFAULT, TEXTMETRIC_LEAD_DEFAULT) != 0 ||
        textmetric_char_adv() != (8ULL + TEXTMETRIC_GAP_DEFAULT)) {
        return -1;
    }
    if (textmetric_set_margins(TEXTMETRIC_MARGIN_DEFAULT, TEXTMETRIC_MARGIN_DEFAULT,
                               TEXTMETRIC_MARGIN_DEFAULT, TEXTMETRIC_MARGIN_DEFAULT) != 0) {
        return -1;
    }
    textmetric_cur.pitch = 1280ULL;
    textmetric_cur.bpp = 32ULL;
    off = textmetric_pixel_offset(2ULL, 1ULL);
    if (off != (1ULL * 1280ULL + 2ULL * 4ULL)) {
        return -1;
    }
    if (textmetric_cell_x(3ULL) != (TEXTMETRIC_MARGIN_DEFAULT + 3ULL * (8ULL + TEXTMETRIC_GAP_DEFAULT))) {
        return -1;
    }
    if (textmetric_cell_y(2ULL) != (TEXTMETRIC_MARGIN_DEFAULT + 2ULL * TEXTMETRIC_LEAD_DEFAULT)) {
        return -1;
    }
    st = textmetric_get();
    if (!st || st->status != TEXTMETRIC_STATUS_OK) {
        return -1;
    }
    return 0;
}
