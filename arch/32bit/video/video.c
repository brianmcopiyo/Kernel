#include "internal.h"

struct fb32_surface fb32_surf;
struct gpu32_state gpu32_st;
struct type32_metrics type32_m;
uint32_t fb32_last_status = FB32_STATUS_OK;
const uint8_t fb32_glyph_A[FB32_GLYPH_ROWS] = {
    0x18U, 0x3CU, 0x66U, 0x66U, 0x7EU, 0x66U, 0x66U, 0x00U
};

uint32_t fb32_bpp_for(uint32_t format) {
    if (format == FB32_FMT_RGB332) {
        return 8U;
    }
    if (format == FB32_FMT_RGB565) {
        return 16U;
    }
    if (format == FB32_FMT_XRGB8888) {
        return 32U;
    }
    return 0U;
}

int fb32_priv_ok(void) {
    if (priv32_is_user()) {
        fb32_last_status = FB32_STATUS_DENIED;
        return 0;
    }
    return 1;
}

int fb32_in_clip(uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
    if (w == 0U || h == 0U) {
        return 0;
    }
    if (x < fb32_surf.clip_x0 || y < fb32_surf.clip_y0) {
        return 0;
    }
    if (x + w < x || y + h < y) {
        return 0;
    }
    if (x + w > fb32_surf.clip_x1 || y + h > fb32_surf.clip_y1) {
        return 0;
    }
    return 1;
}

void type32_recompute(void) {
    if (type32_m.glyph_w > 0xFFFFFFFFU - type32_m.char_gap) {
        type32_m.char_adv = 0xFFFFFFFFU;
    } else {
        type32_m.char_adv = type32_m.glyph_w + type32_m.char_gap;
    }
    if (type32_m.wrap_x == 0U || type32_m.wrap_x > fb32_surf.width) {
        type32_m.wrap_x = fb32_surf.width;
    }
    if (type32_m.wrap_y == 0U || type32_m.wrap_y > fb32_surf.height) {
        type32_m.wrap_y = fb32_surf.height;
    }
}

void fb32_init(void) {
    fb32_surf.width = 320U;
    fb32_surf.height = 200U;
    fb32_surf.format = FB32_FMT_XRGB8888;
    fb32_surf.bpp = 32U;
    fb32_surf.pitch = fb32_surf.width * (fb32_surf.bpp / 8U);
    fb32_surf.clip_x0 = 0U;
    fb32_surf.clip_y0 = 0U;
    fb32_surf.clip_x1 = fb32_surf.width;
    fb32_surf.clip_y1 = fb32_surf.height;
    fb32_surf.clears = 0U;
    fb32_surf.fills = 0U;
    fb32_surf.blits = 0U;
    fb32_surf.glyphs = 0U;
    fb32_surf.faults = 0U;
    fb32_last_status = FB32_STATUS_OK;
    type32_m.glyph_w = FB32_GLYPH_COLS;
    type32_m.glyph_h = FB32_GLYPH_ROWS;
    type32_m.char_gap = TYPE32_GAP_DEFAULT;
    type32_m.word_gap = TYPE32_WORD_DEFAULT;
    type32_m.line_leading = TYPE32_LEAD_DEFAULT;
    type32_m.margin_x = TYPE32_MARGIN_DEFAULT;
    type32_m.margin_y = TYPE32_MARGIN_DEFAULT;
    type32_m.wrap_x = fb32_surf.width;
    type32_m.wrap_y = fb32_surf.height;
    type32_m.fg = 0x00FFFFFFU;
    type32_m.bg = 0x00000000U;
    type32_recompute();
    fb32_surf.clip_x0 = type32_m.margin_x;
    fb32_surf.clip_y0 = type32_m.margin_y;
    fb32_surf.clip_x1 = (fb32_surf.width > type32_m.margin_x)
        ? (fb32_surf.width - type32_m.margin_x) : fb32_surf.width;
    fb32_surf.clip_y1 = (fb32_surf.height > type32_m.margin_y)
        ? (fb32_surf.height - type32_m.margin_y) : fb32_surf.height;
    gpu32_init();
}

void gpu32_init(void) {
    gpu32_st.active = 1U;
    gpu32_st.commands = 0U;
    gpu32_st.cursor_row = 0U;
    gpu32_st.cursor_col = 0U;
    gpu32_st.scroll = 0U;
    gpu32_st.color = 0x00FFFFFFU;
}

uint32_t fb32_width(void) {
    return fb32_surf.width;
}

uint32_t fb32_height(void) {
    return fb32_surf.height;
}

uint32_t fb32_pitch(void) {
    return fb32_surf.pitch;
}

uint32_t fb32_format(void) {
    return fb32_surf.format;
}

uint32_t fb32_bpp(void) {
    return fb32_surf.bpp;
}

uint32_t fb32_status(void) {
    return fb32_last_status;
}

uint32_t fb32_clears(void) {
    return fb32_surf.clears;
}

uint32_t fb32_fills(void) {
    return fb32_surf.fills;
}

uint32_t fb32_blits(void) {
    return fb32_surf.blits;
}

uint32_t fb32_glyphs(void) {
    return fb32_surf.glyphs;
}

uint32_t fb32_faults(void) {
    return fb32_surf.faults;
}

uint32_t fb32_pixel_offset(uint32_t x, uint32_t y) {
    uint32_t bytes = fb32_surf.bpp / 8U;
    uint32_t row;
    uint32_t col;
    uint32_t off;
    if (bytes == 0U || x >= fb32_surf.width || y >= fb32_surf.height) {
        fb32_surf.faults = fb32_surf.faults + 1U;
        return 0U;
    }
    if (!variant_mul32_ok(y, fb32_surf.pitch, &row) || !variant_mul32_ok(x, bytes, &col)) {
        fb32_surf.faults = fb32_surf.faults + 1U;
        return 0U;
    }
    off = row + col;
    if (off < row) {
        fb32_surf.faults = fb32_surf.faults + 1U;
        return 0U;
    }
    return off;
}

int fb32_set_mode(uint32_t width, uint32_t height, uint32_t format) {
    uint32_t bpp;
    if (!fb32_priv_ok()) {
        return -1;
    }
    bpp = fb32_bpp_for(format);
    if (bpp == 0U) {
        fb32_last_status = FB32_STATUS_BADFMT;
        fb32_surf.faults = fb32_surf.faults + 1U;
        return -1;
    }
    if (width == 0U || height == 0U || width > FB32_MAX_WIDTH || height > FB32_MAX_HEIGHT) {
        fb32_last_status = FB32_STATUS_RANGE;
        fb32_surf.faults = fb32_surf.faults + 1U;
        return -1;
    }
    {
        uint32_t pitch = 0;
        if (!variant_mul32_ok(width, bpp / 8U, &pitch) || pitch == 0U) {
            fb32_last_status = FB32_STATUS_RANGE;
            fb32_surf.faults = fb32_surf.faults + 1U;
            return -1;
        }
        fb32_surf.width = width;
        fb32_surf.height = height;
        fb32_surf.format = format;
        fb32_surf.bpp = bpp;
        fb32_surf.pitch = pitch;
    }
    fb32_surf.clip_x0 = 0U;
    fb32_surf.clip_y0 = 0U;
    fb32_surf.clip_x1 = width;
    fb32_surf.clip_y1 = height;
    type32_m.wrap_x = width;
    type32_m.wrap_y = height;
    type32_recompute();
    fb32_last_status = FB32_STATUS_OK;
    (void)gpu32_note_command();
    return 0;
}

int fb32_set_clip(uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1) {
    if (!fb32_priv_ok()) {
        return -1;
    }
    if (x1 <= x0 || y1 <= y0 || x1 > fb32_surf.width || y1 > fb32_surf.height) {
        fb32_last_status = FB32_STATUS_CLIP;
        fb32_surf.faults = fb32_surf.faults + 1U;
        return -1;
    }
    fb32_surf.clip_x0 = x0;
    fb32_surf.clip_y0 = y0;
    fb32_surf.clip_x1 = x1;
    fb32_surf.clip_y1 = y1;
    fb32_last_status = FB32_STATUS_OK;
    return 0;
}

int fb32_clear(uint32_t color) {
    if (!fb32_priv_ok()) {
        return -1;
    }
    (void)color;
    fb32_surf.clears = fb32_surf.clears + 1U;
    fb32_last_status = FB32_STATUS_OK;
    (void)gpu32_note_command();
    return 0;
}

void fb32_fill_rect_u32(uint32_t *fb32, uint32_t pitch_pixels, uint32_t fb_w, uint32_t fb_h, fb32_rect_t r) {
    uint32_t x1;
    uint32_t y1;
    uint32_t py;
    uint32_t px;
    if (!fb32 || pitch_pixels == 0U || r.w == 0U || r.h == 0U) {
        return;
    }
    if (r.x >= fb_w || r.y >= fb_h) {
        return;
    }
    x1 = r.x + r.w;
    y1 = r.y + r.h;
    if (x1 > fb_w || x1 < r.x) {
        x1 = fb_w;
    }
    if (y1 > fb_h || y1 < r.y) {
        y1 = fb_h;
    }
    for (py = r.y; py < y1; py++) {
        uint32_t *row = fb32 + py * pitch_pixels;
        for (px = r.x; px < x1; px++) {
            row[px] = r.color;
        }
    }
}

int fb32_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color) {
    if (!fb32_priv_ok()) {
        return -1;
    }
    if (!fb32_in_clip(x, y, w, h)) {
        fb32_last_status = FB32_STATUS_CLIP;
        fb32_surf.faults = fb32_surf.faults + 1U;
        return -1;
    }
    (void)color;
    fb32_surf.fills = fb32_surf.fills + 1U;
    fb32_last_status = FB32_STATUS_OK;
    (void)gpu32_note_command();
    return 0;
}

int fb32_blit(uint32_t dx, uint32_t dy, uint32_t sx, uint32_t sy, uint32_t w, uint32_t h) {
    if (!fb32_priv_ok()) {
        return -1;
    }
    if (!fb32_in_clip(dx, dy, w, h) || !fb32_in_clip(sx, sy, w, h)) {
        fb32_last_status = FB32_STATUS_CLIP;
        fb32_surf.faults = fb32_surf.faults + 1U;
        return -1;
    }
    fb32_surf.blits = fb32_surf.blits + 1U;
    fb32_last_status = FB32_STATUS_OK;
    (void)gpu32_note_command();
    return 0;
}

int fb32_put_pixel(uint32_t x, uint32_t y, uint32_t color) {
    if (!fb32_priv_ok()) {
        return -1;
    }
    if (!fb32_in_clip(x, y, 1U, 1U)) {
        fb32_last_status = FB32_STATUS_CLIP;
        fb32_surf.faults = fb32_surf.faults + 1U;
        return -1;
    }
    (void)fb32_pixel_offset(x, y);
    framebuffer_put_pixel((uint64_t)x, (uint64_t)y, color);
    fb32_last_status = FB32_STATUS_OK;
    return 0;
}

uint32_t fb32_get_pixel(uint32_t x, uint32_t y) {
    return framebuffer_get_pixel((uint64_t)x, (uint64_t)y);
}

int fb32_draw_glyph(uint32_t x, uint32_t y, const uint8_t *rows, uint32_t fg, uint32_t bg) {
    uint32_t row;
    uint32_t col;
    uint32_t cell_w;
    uint32_t cell_h;
    if (!fb32_priv_ok()) {
        return -1;
    }
    if (!rows) {
        fb32_last_status = FB32_STATUS_RANGE;
        return -1;
    }
    cell_w = type32_m.char_adv;
    cell_h = type32_m.line_leading;
    if (cell_w < type32_m.glyph_w) {
        cell_w = type32_m.glyph_w;
    }
    if (cell_h < type32_m.glyph_h) {
        cell_h = type32_m.glyph_h;
    }
    if (!fb32_in_clip(x, y, cell_w, cell_h)) {
        fb32_last_status = FB32_STATUS_CLIP;
        fb32_surf.faults = fb32_surf.faults + 1U;
        return -1;
    }
    for (row = 0U; row < cell_h; row++) {
        for (col = 0U; col < cell_w; col++) {
            uint32_t color = bg;
            if (row < type32_m.glyph_h && row < FB32_GLYPH_ROWS &&
                col < type32_m.glyph_w && col < FB32_GLYPH_COLS &&
                (rows[row] & (uint8_t)(0x80U >> col)) != 0U) {
                color = fg;
            }
            (void)fb32_pixel_offset(x + col, y + row);
            if (fb32_put_pixel(x + col, y + row, color) != 0) {
                return -1;
            }
        }
    }
    fb32_surf.glyphs = fb32_surf.glyphs + 1U;
    fb32_last_status = FB32_STATUS_OK;
    (void)gpu32_note_command();
    return 0;
}

const struct fb32_surface *fb32_get(void) {
    return &fb32_surf;
}
