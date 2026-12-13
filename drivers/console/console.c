#include "console.h"
#include "../gpu/font.h"
#include "../gpu/framebuffer.h"
#include "../serial/uart16550.h"
#include <stddef.h>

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
static int fb_output_enabled = 1;
static int view_bound = 0;
static uint64_t view_x = 0;
static uint64_t view_y = 0;
static uint64_t view_w = 0;
static uint64_t view_h = 0;
static void (*char_sink)(char c) = 0;
static void (*glyph_before)(void) = 0;
static void (*glyph_after)(void) = 0;
static void (*damage_hook)(uint64_t x, uint64_t y, uint64_t w, uint64_t h) = 0;
static int glyph_pixel_occluded(int32_t px, int32_t py);
static void console_clamp_cursor(void);

#define CONSOLE_KEEP_ROWS 64U
#define CONSOLE_KEEP_COLS 128U
static char keep_buf[CONSOLE_KEEP_ROWS][CONSOLE_KEEP_COLS];
static uint64_t keep_used;
static uint64_t keep_col;
static uint64_t keep_row;
static enum console_ansi_state ansi_state = ANSI_NONE;
static char ansi_buf[32];
static size_t ansi_len = 0;

static void console_keep_clear(void) {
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

static void console_keep_store(uint64_t col, uint64_t row, char ch) {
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

static void console_keep_scroll(void) {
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

static void console_recompute_grid(const struct framebuffer_info *fb) {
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
}

static void console_scroll_viewport_guarded(void) {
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

static void __attribute__((no_caller_saved_registers)) console_newline(void) {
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

static void console_mark_cell(uint64_t col, uint64_t row) {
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

static void console_clamp_cursor(void) {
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

static int console_cell_in_viewport(uint64_t col, uint64_t row) {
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

static int (*glyph_occlude)(int32_t win_id, int32_t x0, int32_t y0, int32_t x1, int32_t y1) = 0;

void console_set_glyph_occlude(int (*fn)(int32_t win_id, int32_t x0, int32_t y0, int32_t x1, int32_t y1)) {
    glyph_occlude = fn;
}

static int32_t clip_i32_min(int32_t a, int32_t b) {
    return a < b ? a : b;
}

static int32_t clip_i32_max(int32_t a, int32_t b) {
    return a > b ? a : b;
}

static int glyph_pixel_occluded(int32_t px, int32_t py) {
    if (!glyph_occlude) {
        return 0;
    }
    return glyph_occlude(TERMINAL_WINDOW_ID, px, py, px + 1, py + 1);
}

static int glyph_cell_occluded(int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
    if (!glyph_occlude) {
        return 0;
    }
    return glyph_occlude(TERMINAL_WINDOW_ID, x0, y0, x1, y1);
}

static void console_put_pixel_guarded(int32_t px, int32_t py, uint32_t color, int32_t vx, int32_t vy, int32_t vw,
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

static uint8_t console_buf_cell_or_space(int32_t col, int32_t row) {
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

static void console_draw_cell_in_viewport(int32_t cell_col, int32_t cell_row, uint8_t ch, uint32_t fg, uint32_t bg,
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

static void console_draw_text_cursor(int32_t cur_col, int32_t cur_row, uint32_t cur_color, int32_t clip_x, int32_t clip_y,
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

static void __attribute__((no_caller_saved_registers)) console_draw_char(char c) {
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
