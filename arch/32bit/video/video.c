#include "video.h"
#include "priv.h"
#include "ipc.h"

static struct fb32_surface fb32_surf;
static struct gpu32_state gpu32_st;
static struct type32_metrics type32_m;
static uint32_t fb32_last_status = FB32_STATUS_OK;
static const uint8_t fb32_glyph_A[FB32_GLYPH_ROWS] = {
    0x18U, 0x3CU, 0x66U, 0x66U, 0x7EU, 0x66U, 0x66U, 0x00U
};

static uint32_t fb32_bpp_for(uint32_t format) {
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

static int fb32_priv_ok(void) {
    if (priv32_is_user()) {
        fb32_last_status = FB32_STATUS_DENIED;
        return 0;
    }
    return 1;
}

static int fb32_in_clip(uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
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

static void type32_recompute(void) {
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
    (void)color;
    (void)fb32_pixel_offset(x, y);
    fb32_last_status = FB32_STATUS_OK;
    return 0;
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
