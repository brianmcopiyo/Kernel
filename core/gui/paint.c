#include "desktop_internal.h"
#include "widget_internal.h"
#include "theme.h"
#include "cursor.h"
#include "paint.h"

static int clip_on;
static int32_t clip_x;
static int32_t clip_y;
static int32_t clip_w;
static int32_t clip_h;
static int32_t paint_win_ctx = -1;

typedef ui_rect_t fb_rect_t;
typedef ui_z_node_t z_entry_t;
typedef ui_rect_t rect_i32_t;

static z_entry_t g_f2b_order[GUI_WINDOW_MAX];
static int32_t g_f2b_front_limit;
static int g_f2b_active;

static int32_t ui_min_i32(int32_t a, int32_t b) {
    return a < b ? a : b;
}

static int32_t ui_max_i32(int32_t a, int32_t b) {
    return a > b ? a : b;
}

int32_t paint_clamp_i32(int32_t v, int32_t lo, int32_t hi) {
    if (hi < lo) {
        return lo;
    }
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

static int32_t i32_min_val(int32_t a, int32_t b) {
    return ui_min_i32(a, b);
}

static int32_t i32_max_val(int32_t a, int32_t b) {
    return ui_max_i32(a, b);
}

static int ui_rect_overlap(ui_rect_t a, ui_rect_t b) {
    if (a.w <= 0 || a.h <= 0 || b.w <= 0 || b.h <= 0) {
        return 0;
    }
    if (a.x + a.w <= b.x || b.x + b.w <= a.x) {
        return 0;
    }
    if (a.y + a.h <= b.y || b.y + b.h <= a.y) {
        return 0;
    }
    return 1;
}

static int span_hits(int32_t x, int32_t y, int32_t w, int32_t h, int32_t dx, int32_t dy, int32_t dw, int32_t dh) {
    ui_rect_t a;
    ui_rect_t b;
    a.x = x;
    a.y = y;
    a.w = w;
    a.h = h;
    b.x = dx;
    b.y = dy;
    b.w = dw;
    b.h = dh;
    return ui_rect_overlap(a, b);
}

static int build_front_to_back_order(z_entry_t *out_list, int32_t max_entries) {
    int32_t count = 0;
    int32_t i;
    int32_t j;
    for (i = 0; i < (int32_t)GUI_WINDOW_MAX && count < max_entries; i++) {
        struct gui_window *w = window_slot_active(i);
        if (!w || w->minimized) {
            continue;
        }
        out_list[count].win_id = i;
        out_list[count].z = w->z;
        count += 1;
    }
    for (i = 0; i < count; i++) {
        for (j = i + 1; j < count; j++) {
            int swap = 0;
            if (out_list[j].z > out_list[i].z) {
                swap = 1;
            } else if (out_list[j].z == out_list[i].z && out_list[j].win_id < out_list[i].win_id) {
                swap = 1;
            }
            if (swap) {
                z_entry_t tmp = out_list[i];
                out_list[i] = out_list[j];
                out_list[j] = tmp;
            }
        }
    }
    return count;
}

static int pixel_covered_by_painted_fronts(const z_entry_t *order, int32_t front_limit, int32_t px, int32_t py) {
    int32_t i;
    for (i = 0; i < front_limit; i++) {
        struct gui_window *top = window_slot_active(order[i].win_id);
        int32_t th;
        if (!top || top->minimized) {
            continue;
        }
        th = window_current_height(top);
        if (px >= (int32_t)top->x && px < (int32_t)top->x + (int32_t)top->w && py >= (int32_t)top->y &&
            py < (int32_t)top->y + th) {
            return 1;
        }
    }
    return 0;
}

static int collect_higher_occluders(int32_t win_id, ui_rect_t clip, ui_rect_t *out_occ, int32_t max_occ) {
    struct gui_window *self = win_id >= 0 ? window_slot_active(win_id) : 0;
    uint32_t self_z = self ? self->z : 0U;
    int32_t n = 0;
    int32_t i;
    for (i = 0; i < (int32_t)GUI_WINDOW_MAX && n < max_occ; i++) {
        struct gui_window *top;
        ui_rect_t r;
        if (i == win_id) {
            continue;
        }
        top = window_slot_active(i);
        if (!top || top->minimized) {
            continue;
        }
        if (win_id >= 0 && top->z <= self_z) {
            continue;
        }
        r.x = (int32_t)top->x;
        r.y = (int32_t)top->y;
        r.w = (int32_t)top->w;
        r.h = window_current_height(top);
        if (ui_rect_overlap(r, clip)) {
            out_occ[n] = r;
            n += 1;
        }
    }
    return n;
}

static int occ_list_contains(const ui_rect_t *occ, int32_t occ_n, int32_t px, int32_t py) {
    int32_t i;
    for (i = 0; i < occ_n; i++) {
        if (px >= occ[i].x && px < occ[i].x + occ[i].w && py >= occ[i].y && py < occ[i].y + occ[i].h) {
            return 1;
        }
    }
    return 0;
}

static int pixel_occluded_now(int32_t win_id, int32_t px, int32_t py) {
    ui_rect_t pt;
    ui_rect_t occ[GUI_WINDOW_MAX];
    int32_t occ_n;
    int32_t wid = win_id;
    if (g_f2b_active && wid < 0 && g_f2b_front_limit > 0) {
        return pixel_covered_by_painted_fronts(g_f2b_order, g_f2b_front_limit, px, py);
    }
    if (wid < 0 && paint_win_ctx >= 0) {
        wid = paint_win_ctx;
    }
    pt.x = px;
    pt.y = py;
    pt.w = 1;
    pt.h = 1;
    occ_n = collect_higher_occluders(wid, pt, occ, (int32_t)GUI_WINDOW_MAX);
    return occ_list_contains(occ, occ_n, px, py);
}

int point_occluded_by_higher_window(int32_t win_id, int32_t px, int32_t py) {
    return pixel_occluded_now(win_id, px, py);
}

int box_intersects_top_occluder(int32_t win_id, int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
    int32_t px;
    int32_t py;
    if (x1 <= x0 || y1 <= y0) {
        return 0;
    }
    if (x1 - x0 == 1 && y1 - y0 == 1) {
        return pixel_occluded_now(win_id, x0, y0);
    }
    for (py = y0; py < y1; py++) {
        for (px = x0; px < x1; px++) {
            if (!pixel_occluded_now(win_id, px, py)) {
                return 0;
            }
        }
    }
    return 1;
}

static void fill_span_front_priority(const z_entry_t *order, int32_t front_limit, int32_t rx, int32_t ry, int32_t rw,
                                     int32_t rh, fb_rect_t clip, uint32_t color) {
    int32_t x0;
    int32_t y0;
    int32_t x1;
    int32_t y1;
    int32_t py;
    if (rw <= 0 || rh <= 0 || clip.w <= 0 || clip.h <= 0) {
        return;
    }
    x0 = ui_max_i32(rx, clip.x);
    y0 = ui_max_i32(ry, clip.y);
    x1 = ui_min_i32(rx + rw, clip.x + clip.w);
    y1 = ui_min_i32(ry + rh, clip.y + clip.h);
    if (x1 <= x0 || y1 <= y0) {
        return;
    }
    for (py = y0; py < y1; py++) {
        int32_t span_x = -1;
        int32_t px;
        for (px = x0; px < x1; px++) {
            int32_t cov = pixel_covered_by_painted_fronts(order, front_limit, px, py);
            if (!cov && span_x < 0) {
                span_x = px;
            } else if (cov && span_x >= 0) {
                (void)libgui_surface_fill((uint64_t)span_x, (uint64_t)py, (uint64_t)(px - span_x), 1ULL, color);
                span_x = -1;
            }
        }
        if (span_x >= 0) {
            (void)libgui_surface_fill((uint64_t)span_x, (uint64_t)py, (uint64_t)(x1 - span_x), 1ULL, color);
        }
    }
}

void paint_span_filtered(int32_t win_id, int32_t rx, int32_t ry, int32_t rw, int32_t rh, ui_rect_t clip,
                         uint32_t color) {
    int32_t x0;
    int32_t y0;
    int32_t x1;
    int32_t y1;
    int32_t py;
    int32_t wid;
    ui_rect_t sub;
    ui_rect_t occ[GUI_WINDOW_MAX];
    int32_t occ_n;
    if (rw <= 0 || rh <= 0 || clip.w <= 0 || clip.h <= 0) {
        return;
    }
    x0 = ui_max_i32(rx, clip.x);
    y0 = ui_max_i32(ry, clip.y);
    x1 = ui_min_i32(rx + rw, clip.x + clip.w);
    y1 = ui_min_i32(ry + rh, clip.y + clip.h);
    if (x1 <= x0 || y1 <= y0) {
        return;
    }
    wid = win_id;
    if (wid < 0 && paint_win_ctx >= 0) {
        wid = paint_win_ctx;
    }
    if (g_f2b_active && wid < 0 && g_f2b_front_limit > 0) {
        fill_span_front_priority(g_f2b_order, g_f2b_front_limit, x0, y0, x1 - x0, y1 - y0, clip, color);
        return;
    }
    sub.x = x0;
    sub.y = y0;
    sub.w = x1 - x0;
    sub.h = y1 - y0;
    occ_n = collect_higher_occluders(wid, sub, occ, (int32_t)GUI_WINDOW_MAX);
    if (occ_n == 0) {
        (void)libgui_surface_fill((uint64_t)x0, (uint64_t)y0, (uint64_t)(x1 - x0), (uint64_t)(y1 - y0), color);
        return;
    }
    for (py = y0; py < y1; py++) {
        int32_t run_start = -1;
        int32_t px;
        for (px = x0; px < x1; px++) {
            int32_t hidden = occ_list_contains(occ, occ_n, px, py);
            if (!hidden && run_start < 0) {
                run_start = px;
            } else if (hidden && run_start >= 0) {
                (void)libgui_surface_fill((uint64_t)run_start, (uint64_t)py, (uint64_t)(px - run_start), 1ULL, color);
                run_start = -1;
            }
        }
        if (run_start >= 0) {
            (void)libgui_surface_fill((uint64_t)run_start, (uint64_t)py, (uint64_t)(x1 - run_start), 1ULL, color);
        }
    }
}

void paint_rect_for_window(int32_t win_id, int32_t rx, int32_t ry, int32_t rw, int32_t rh, rect_i32_t clip,
                           uint32_t color) {
    paint_span_filtered(win_id, rx, ry, rw, rh, clip, color);
}

void paint_span_unoccluded(int32_t win_id, int32_t rx, int32_t ry, int32_t rw, int32_t rh, int32_t dx, int32_t dy,
                           int32_t dw, int32_t dh, uint32_t color) {
    ui_rect_t clip;
    clip.x = dx;
    clip.y = dy;
    clip.w = dw;
    clip.h = dh;
    paint_span_filtered(win_id, rx, ry, rw, rh, clip, color);
}

void paint_clipped_fill(int32_t rx, int32_t ry, int32_t rw, int32_t rh, int32_t dx, int32_t dy, int32_t dw, int32_t dh,
                        uint32_t color) {
    if (g_f2b_active || paint_win_ctx >= 0) {
        int32_t wid = paint_win_ctx >= 0 ? paint_win_ctx : -1;
        paint_span_unoccluded(wid, rx, ry, rw, rh, dx, dy, dw, dh, color);
        return;
    }
    {
        int32_t x0 = i32_max_val(rx, dx);
        int32_t y0 = i32_max_val(ry, dy);
        int32_t x1 = i32_min_val(rx + rw, dx + dw);
        int32_t y1 = i32_min_val(ry + rh, dy + dh);
        if (x1 > x0 && y1 > y0) {
            (void)libgui_surface_fill((uint64_t)x0, (uint64_t)y0, (uint64_t)(x1 - x0), (uint64_t)(y1 - y0), color);
        }
    }
}

static uint64_t term_cx;
static uint64_t term_cy;
static uint64_t term_cw;
static uint64_t term_ch;
static int term_bound;

uint32_t rgb(uint8_t r, uint8_t g, uint8_t b) {
    return framebuffer_pack_rgb(r, g, b);
}

uint32_t col_desktop(void) {
    const ui_palette_bundle_t *b = gui_theme_bundle();
    if (b) {
        return b->desktop_bg;
    }
    return rgb(15, 23, 42);
}

uint32_t col_panel(void) {
    const ui_palette_bundle_t *b = gui_theme_bundle();
    if (b) {
        return b->top_bar_bg;
    }
    return rgb(17, 24, 39);
}

uint32_t col_term(void) {
    const ui_palette_bundle_t *b = gui_theme_bundle();
    if (b) {
        return b->term_bg;
    }
    return rgb(11, 18, 32);
}

uint32_t col_text(void) {
    const ui_palette_bundle_t *b = gui_theme_bundle();
    if (b) {
        return b->text_fg;
    }
    return rgb(226, 232, 240);
}

uint32_t col_muted(void) {
    return rgb(148, 163, 184);
}

uint32_t col_line(void) {
    const ui_palette_bundle_t *b = gui_theme_bundle();
    if (b) {
        return b->grid_line;
    }
    return rgb(51, 65, 85);
}

uint32_t col_accent(void) {
    const ui_palette_bundle_t *b = gui_theme_bundle();
    if (b) {
        return b->pill_active;
    }
    {
        const struct gui_palette *pal = gui_palette();
        if (pal != 0) {
            return pal->accent;
        }
    }
    return rgb(56, 189, 248);
}

uint32_t current_cursor_accent(void) {
    uint32_t accent = cursor_accent_color();
    if (accent != 0U) {
        return accent;
    }
    return col_accent();
}

static void draw_glyph_occluded(uint64_t x, uint64_t y, char ch, uint32_t fg, uint32_t bg) {
    unsigned char uc = (unsigned char)ch;
    const uint8_t *glyph = (uc < 128U) ? font8x8_basic[uc] : font8x8_basic[(unsigned char)'?'];
    uint64_t gw = font_glyph_width();
    uint64_t gh = font_glyph_height();
    uint64_t cell_w = font_char_advance();
    uint64_t cell_h = font_line_leading();
    uint64_t row;
    uint64_t col;
    if (gw == 0ULL) {
        gw = 8ULL;
    }
    if (gh == 0ULL) {
        gh = 8ULL;
    }
    if (cell_w < gw) {
        cell_w = gw;
    }
    if (cell_h < gh) {
        cell_h = gh;
    }
    for (row = 0ULL; row < cell_h; row++) {
        uint8_t bits = (row < gh) ? glyph[row] : 0U;
        for (col = 0ULL; col < cell_w; col++) {
            int32_t px = (int32_t)(x + col);
            int32_t py = (int32_t)(y + row);
            uint32_t color;
            if (g_f2b_active) {
                if (pixel_covered_by_painted_fronts(g_f2b_order, g_f2b_front_limit, px, py)) {
                    continue;
                }
            } else if (paint_win_ctx >= 0 && point_occluded_by_higher_window(paint_win_ctx, px, py)) {
                continue;
            }
            if (clip_on && (px < clip_x || py < clip_y || px >= clip_x + clip_w || py >= clip_y + clip_h)) {
                continue;
            }
            color = bg;
            if (row < gh && col < gw && (bits & (uint8_t)(0x80u >> col)) != 0) {
                color = fg;
            }
            framebuffer_put_pixel(x + col, y + row, color);
        }
    }
}

void draw_str(uint64_t x, uint64_t y, const char *text, uint32_t fg, uint32_t bg) {
    uint64_t adv = font_char_advance();
    uint64_t lead = font_line_leading();
    if (adv == 0ULL) {
        adv = 10ULL;
    }
    if (lead == 0ULL) {
        lead = 14ULL;
    }
    if (!text) {
        return;
    }
    while (*text != '\0') {
        if (!damage_clip_active() || damage_overflow() != 0U || damage_intersects(x, y, adv, lead)) {
            if (g_f2b_active || paint_win_ctx >= 0) {
                draw_glyph_occluded(x, y, *text, fg, bg);
            } else {
                font_draw_glyph(x, y, *text, fg, bg);
            }
        }
        x += adv;
        text++;
    }
}

void draw_str_clipped(int32_t x, int32_t y, const char *text, uint32_t fg, uint32_t bg, int32_t cx, int32_t cy,
                      int32_t cw, int32_t ch) {
    int prev_clip = clip_on;
    int32_t prev_x = clip_x;
    int32_t prev_y = clip_y;
    int32_t prev_w = clip_w;
    int32_t prev_h = clip_h;
    clip_on = 1;
    clip_x = cx;
    clip_y = cy;
    clip_w = cw;
    clip_h = ch;
    draw_str((uint64_t)x, (uint64_t)y, text, fg, bg);
    clip_on = prev_clip;
    clip_x = prev_x;
    clip_y = prev_y;
    clip_w = prev_w;
    clip_h = prev_h;
}

static void draw_glyph_checked(uint64_t x, uint64_t y, char ch, uint32_t fg, uint32_t bg) {
    if (g_f2b_active || paint_win_ctx >= 0) {
        draw_glyph_occluded(x, y, ch, fg, bg);
        return;
    }
    font_draw_glyph(x, y, ch, fg, bg);
}

void draw_u64(uint64_t x, uint64_t y, uint64_t value, uint32_t fg, uint32_t bg) {
    char buf[24];
    int n = 0;
    int i;
    uint64_t adv = font_char_advance();
    if (adv == 0ULL) {
        adv = 10ULL;
    }
    if (value == 0ULL) {
        draw_glyph_checked(x, y, '0', fg, bg);
        return;
    }
    while (value > 0ULL && n < 20) {
        buf[n++] = (char)('0' + (value % 10ULL));
        value /= 10ULL;
    }
    for (i = n - 1; i >= 0; i--) {
        draw_glyph_checked(x, y, buf[i], fg, bg);
        x += adv;
    }
}

void draw_hex64(uint64_t x, uint64_t y, uint64_t value, uint32_t fg, uint32_t bg) {
    static const char hex[] = "0123456789abcdef";
    uint64_t adv = font_char_advance();
    unsigned int shift;
    if (adv == 0ULL) {
        adv = 10ULL;
    }
    draw_glyph_checked(x, y, '0', fg, bg);
    x += adv;
    draw_glyph_checked(x, y, 'x', fg, bg);
    x += adv;
    for (shift = 60U;; shift -= 4U) {
        draw_glyph_checked(x, y, hex[(value >> shift) & 0xFULL], fg, bg);
        x += adv;
        if (shift == 0U) {
            break;
        }
    }
}

const char *theme_name(void) {
    uint32_t t = gui_theme();
    if (t == GUI_THEME_LIGHT) {
        return "Light";
    }
    if (t == GUI_THEME_HIGH) {
        return "Contrast";
    }
    return "Dark";
}

static int rect_inside(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint64_t ox, uint64_t oy, uint64_t ow,
                       uint64_t oh) {
    uint64_t x1;
    uint64_t y1;
    uint64_t ox1;
    uint64_t oy1;
    if (w == 0ULL || h == 0ULL || ow == 0ULL || oh == 0ULL) {
        return 0;
    }
    x1 = x + w;
    y1 = y + h;
    ox1 = ox + ow;
    oy1 = oy + oh;
    return (x >= ox && y >= oy && x1 <= ox1 && y1 <= oy1) ? 1 : 0;
}

static int wallpaper_rect_obscured(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint64_t sw, uint64_t sh) {
    libgui_taskbar_t bar;
    uint32_t i;
    if (rect_inside(x, y, w, h, 0ULL, 0ULL, sw, DESKTOP_BAR_H)) {
        return 1;
    }
    libgui_taskbar_layout(&bar, (int32_t)sw, (int32_t)sh, (int32_t)DESKTOP_DOCK_H, 40, 8);
    if (rect_inside(x, y, w, h, (uint64_t)bar.x, (uint64_t)bar.y, (uint64_t)bar.w, (uint64_t)bar.h)) {
        return 1;
    }
    for (i = 0U; i < GUI_WINDOW_MAX; i++) {
        uint64_t wx;
        uint64_t wy;
        uint64_t ww;
        uint64_t wh;
        if (widget_window_rect(i, &wx, &wy, &ww, &wh) != 0) {
            continue;
        }
        if (rect_inside(x, y, w, h, wx, wy, ww, wh)) {
            return 1;
        }
    }
    return 0;
}

void paint_wallpaper(uint64_t sw, uint64_t sh) {
    libgui_desktop_set_palette(&desktop_layer, col_desktop(), rgb(30, 41, 59), col_accent());
    libgui_desktop_paint_damaged(&desktop_layer, 0, 0, (int32_t)sw, (int32_t)sh);
}

void paint_wallpaper_damage(uint64_t sw, uint64_t sh) {
    uint32_t i;
    uint32_t n;
    if (damage_is_full()) {
        paint_wallpaper(sw, sh);
        return;
    }
    n = compositor_dirty_count();
    libgui_desktop_set_palette(&desktop_layer, col_desktop(), rgb(30, 41, 59), col_accent());
    for (i = 0U; i < n; i++) {
        const struct gui_rect *d = compositor_dirty_at(i);
        if (!d) {
            continue;
        }
        if (wallpaper_rect_obscured(d->x, d->y, d->w, d->h, sw, sh)) {
            continue;
        }
        libgui_desktop_paint_damaged(&desktop_layer, (int32_t)d->x, (int32_t)d->y, (int32_t)d->w, (int32_t)d->h);
    }
}

void paint_top_bar(uint64_t sw) {
    struct pmm_stats stats = pmm_get_stats();
    struct rtc_wall_time wall;
    uint32_t bar = col_panel();
    uint32_t fg = col_text();
    uint32_t muted = col_muted();
    uint64_t right = sw > 220ULL ? sw - 220ULL : 8ULL;
    if (clip_on) {
        paint_clipped_fill(0, 0, (int32_t)sw, (int32_t)DESKTOP_BAR_H, clip_x, clip_y, clip_w, clip_h, bar);
        paint_clipped_fill(0, (int32_t)DESKTOP_BAR_H - 1, (int32_t)sw, 1, clip_x, clip_y, clip_w, clip_h, col_line());
    } else {
        (void)libgui_surface_fill(0ULL, 0ULL, sw, DESKTOP_BAR_H, bar);
        (void)libgui_surface_fill(0ULL, DESKTOP_BAR_H - 1ULL, sw, 1ULL, col_line());
    }
    draw_str(10ULL, 8ULL, "Kernel x86_64", fg, bar);
    draw_str(160ULL, 8ULL, theme_name(), col_accent(), bar);
    draw_str(230ULL, 8ULL, "Free pages", muted, bar);
    draw_u64(330ULL, 8ULL, stats.free_pages, fg, bar);
    draw_str(400ULL, 8ULL, "SMP", muted, bar);
    draw_u64(440ULL, 8ULL, (uint64_t)smp_cpu_count(), fg, bar);
    rtc_get_wall(&wall);
    draw_u64(right, 8ULL, (uint64_t)wall.hour, fg, bar);
    draw_str(right + 24ULL, 8ULL, ":", fg, bar);
    draw_u64(right + 34ULL, 8ULL, (uint64_t)wall.minute, fg, bar);
    draw_str(right + 70ULL, 8ULL, "up", muted, bar);
    draw_u64(right + 94ULL, 8ULL, rtc_uptime_seconds(), fg, bar);
}

void paint_window_chrome(uint32_t id, const char *title, uint32_t client) {
    libgui_form_t form;
    uint32_t title_c;
    uint32_t frame;
    int32_t eh;
    if (widget_fill_form(id, &form) != 0) {
        return;
    }
    title_c = form.focused ? rgb(30, 41, 59) : rgb(15, 23, 42);
    if (gui_theme() == GUI_THEME_LIGHT) {
        title_c = form.focused ? rgb(203, 213, 225) : rgb(226, 232, 240);
    }
    frame = form.focused ? col_accent() : col_line();
    form.title_color = title_c;
    form.border_color = frame;
    form.client_color = client;
    eh = form.minimized ? form.title_h + form.border_px * 2 : form.h;
    libgui_form_set_occlude_win((int32_t)id);
    if (clip_on) {
        if (!span_hits(form.x, form.y, form.w, eh, clip_x, clip_y, clip_w, clip_h)) {
            libgui_form_set_occlude_win(-1);
            return;
        }
        libgui_form_paint_damaged(&form, clip_x, clip_y, clip_w, clip_h);
    } else {
        libgui_form_paint_damaged(&form, form.x, form.y, form.w, eh);
    }
    libgui_form_set_occlude_win(-1);
    if (!clip_on || span_hits(form.x + 8, form.y + 4, 180, 16, clip_x, clip_y, clip_w, clip_h)) {
        draw_str((uint64_t)form.x + 10ULL, (uint64_t)form.y + 8ULL, title, col_text(), title_c);
    }
}

void paint_sysmon(uint64_t sw, uint64_t sh) {
    uint64_t x;
    uint64_t y;
    uint64_t w;
    uint64_t h;
    uint64_t cx;
    uint64_t cy;
    uint64_t lead;
    uint32_t bg;
    struct pmm_stats stats;
    uint32_t pct;
    (void)sw;
    (void)sh;
    if (widget_window_rect(sys_id, &x, &y, &w, &h) != 0) {
        return;
    }
    bg = col_panel();
    if (!g_f2b_active) {
        paint_window_chrome(sys_id, "System Monitor", bg);
    }
    lead = font_line_leading();
    if (lead == 0ULL) {
        lead = 14ULL;
    }
    cx = x + DESKTOP_PAD;
    cy = y + GUI_TITLE_PX + 8ULL;
    stats = pmm_get_stats();
    if (!clip_on || span_hits((int32_t)cx, (int32_t)cy, 220, (int32_t)lead, clip_x, clip_y, clip_w, clip_h)) {
        draw_str(cx, cy, "Architecture  64-bit", col_text(), bg);
    }
    cy += lead;
    if (!clip_on || span_hits((int32_t)cx, (int32_t)cy, 220, (int32_t)lead, clip_x, clip_y, clip_w, clip_h)) {
        draw_str(cx, cy, "Base", col_muted(), bg);
        draw_hex64(cx + 50ULL, cy, variant_kernel_base(), col_text(), bg);
    }
    cy += lead;
    if (!clip_on || span_hits((int32_t)cx, (int32_t)cy, 220, (int32_t)lead, clip_x, clip_y, clip_w, clip_h)) {
        draw_str(cx, cy, "Free pages", col_muted(), bg);
        draw_u64(cx + 100ULL, cy, stats.free_pages, col_text(), bg);
    }
    cy += lead;
    if (!clip_on || span_hits((int32_t)cx, (int32_t)cy, 160, (int32_t)lead, clip_x, clip_y, clip_w, clip_h)) {
        draw_str(cx, cy, "Tasks", col_muted(), bg);
        draw_u64(cx + 60ULL, cy, (uint64_t)sched_runnable_count(), col_text(), bg);
    }
    cy += lead;
    if (!clip_on || span_hits((int32_t)cx, (int32_t)cy, 160, (int32_t)lead, clip_x, clip_y, clip_w, clip_h)) {
        draw_str(cx, cy, "Jobs", col_muted(), bg);
        draw_u64(cx + 50ULL, cy, (uint64_t)job_count(), col_text(), bg);
    }
    cy += lead;
    if (!clip_on || span_hits((int32_t)cx, (int32_t)cy, 220, (int32_t)lead, clip_x, clip_y, clip_w, clip_h)) {
        draw_str(cx, cy, "GPU  Limine Linear FB", col_text(), bg);
    }
    cy += lead + 4ULL;
    if (stats.total_pages == 0ULL) {
        pct = 0U;
    } else if (stats.free_pages >= stats.total_pages) {
        pct = 100U;
    } else {
        pct = (uint32_t)((stats.free_pages * 100ULL) / stats.total_pages);
    }
    if (clip_on) {
        paint_clipped_fill((int32_t)cx, (int32_t)cy, w > 32ULL ? (int32_t)(w - 32ULL) : 8, 8, clip_x, clip_y, clip_w,
                           clip_h, col_line());
    } else {
        (void)libgui_surface_fill(cx, cy, w > 32ULL ? w - 32ULL : 8ULL, 8ULL, col_line());
    }
    if (pct > 0U && w > 32ULL) {
        uint64_t fill = ((w - 32ULL) * (uint64_t)pct) / 100ULL;
        if (clip_on) {
            paint_clipped_fill((int32_t)cx, (int32_t)cy, (int32_t)(fill == 0ULL ? 1ULL : fill), 8, clip_x, clip_y, clip_w,
                               clip_h, col_accent());
        } else {
            (void)libgui_surface_fill(cx, cy, fill == 0ULL ? 1ULL : fill, 8ULL, col_accent());
        }
    }
}

void paint_about(void) {
    uint64_t x;
    uint64_t y;
    uint64_t w;
    uint64_t h;
    uint32_t bg;
    if (widget_window_rect(about_id, &x, &y, &w, &h) != 0) {
        return;
    }
    bg = col_panel();
    if (!g_f2b_active) {
        paint_window_chrome(about_id, "About", bg);
    }
    if (!clip_on || span_hits((int32_t)(x + DESKTOP_PAD), (int32_t)(y + GUI_TITLE_PX + 10ULL), 240, 16, clip_x, clip_y,
                              clip_w, clip_h)) {
        draw_str(x + DESKTOP_PAD, y + GUI_TITLE_PX + 10ULL, "Pixel desktop on Limine FB", col_text(), bg);
    }
    (void)w;
    (void)h;
}

static int32_t active_focused_dock_slot(void) {
    int32_t focused_id = -1;
    int32_t best_id = -1;
    uint32_t best_z = 0U;
    int32_t pick;
    int32_t i;
    for (i = 0; i < (int32_t)GUI_WINDOW_MAX; i++) {
        struct gui_window *w = window_slot_active(i);
        if (!w || w->minimized) {
            continue;
        }
        if (w->focused) {
            focused_id = i;
        }
        if (best_id < 0 || w->z > best_z || (w->z == best_z && i < best_id)) {
            best_id = i;
            best_z = w->z;
        }
    }
    pick = focused_id >= 0 ? focused_id : best_id;
    if (pick >= 0 && (uint32_t)pick == term_id) {
        return 0;
    }
    if (pick >= 0 && (uint32_t)pick == sys_id) {
        return 1;
    }
    if (pick >= 0 && about_id != 0xFFFFFFFFU && (uint32_t)pick == about_id) {
        return 2;
    }
    return -1;
}

static void dock_draw_pill_label(ui_rect_t box, ui_rect_t clip, uint32_t fill_col, uint32_t text_col,
                                 const char *label) {
    int32_t len = 0;
    int32_t text_w;
    int32_t tx;
    int32_t ty;
    if (!span_hits(box.x, box.y, box.w, box.h, clip.x, clip.y, clip.w, clip.h)) {
        return;
    }
    paint_span_filtered(-1, box.x, box.y, box.w, box.h, clip, fill_col);
    while (label && label[len] != '\0') {
        len += 1;
    }
    text_w = len * 8;
    tx = box.x + (box.w - text_w) / 2;
    if (tx < box.x + 4) {
        tx = box.x + 4;
    }
    ty = box.y + (box.h - 8) / 2;
    draw_str_clipped(tx, ty, label, text_col, fill_col, clip.x, clip.y, clip.w, clip.h);
}

void paint_dock(uint64_t sw, uint64_t sh) {
    libgui_taskbar_t bar;
    int32_t slot;
    ui_rect_t clip;
    ui_rect_t term_box;
    ui_rect_t sysmon_box;
    ui_rect_t about_box;
    ui_rect_t theme_box;
    uint32_t fill_term;
    uint32_t fill_sys;
    uint32_t fill_abt;
    uint32_t fill_theme;
    libgui_taskbar_layout(&bar, (int32_t)sw, (int32_t)sh, (int32_t)DESKTOP_DOCK_H, 40, 8);
    libgui_taskbar_set_palette(&bar, col_panel(), col_line(), col_accent(), rgb(30, 41, 59), col_text());
    slot = active_focused_dock_slot();
    if (clip_on) {
        clip.x = clip_x;
        clip.y = clip_y;
        clip.w = clip_w;
        clip.h = clip_h;
    } else {
        clip.x = bar.x;
        clip.y = bar.y;
        clip.w = bar.w;
        clip.h = bar.h;
    }
    libgui_taskbar_set_occlude(1);
    libgui_taskbar_paint_chrome(&bar, clip.x, clip.y, clip.w, clip.h);
    libgui_taskbar_set_occlude(0);
    term_box.x = bar.term_box.x;
    term_box.y = bar.term_box.y;
    term_box.w = bar.term_box.w;
    term_box.h = bar.term_box.h;
    sysmon_box.x = bar.sysmon_box.x;
    sysmon_box.y = bar.sysmon_box.y;
    sysmon_box.w = bar.sysmon_box.w;
    sysmon_box.h = bar.sysmon_box.h;
    about_box.x = bar.about_box.x;
    about_box.y = bar.about_box.y;
    about_box.w = bar.about_box.w;
    about_box.h = bar.about_box.h;
    theme_box.x = bar.theme_box.x;
    theme_box.y = bar.theme_box.y;
    theme_box.w = bar.theme_box.w;
    theme_box.h = bar.theme_box.h;
    {
        const ui_palette_bundle_t *b = gui_theme_bundle();
        uint32_t inactive = b ? b->pill_inactive : rgb(30, 41, 59);
        fill_term = slot == 0 ? col_accent() : inactive;
        fill_sys = slot == 1 ? col_accent() : inactive;
        fill_abt = slot == 2 ? col_accent() : inactive;
        fill_theme = inactive;
    }
    dock_draw_pill_label(term_box, clip, fill_term, col_text(), "Terminal");
    dock_draw_pill_label(sysmon_box, clip, fill_sys, col_text(), "System Monitor");
    dock_draw_pill_label(about_box, clip, fill_abt, col_text(), "About");
    dock_draw_pill_label(theme_box, clip, fill_theme, col_text(), theme_name());
}

void sync_terminal_viewport_preserve_text(void) {
    libgui_form_t form;
    int32_t cx;
    int32_t cy;
    int32_t cw;
    int32_t ch;
    if (widget_fill_form(term_id, &form) != 0 || form.minimized) {
        return;
    }
    libgui_form_client_rect(&form, &cx, &cy, &cw, &ch);
    term_cx = (uint64_t)cx;
    term_cy = (uint64_t)cy;
    term_cw = (uint64_t)cw;
    term_ch = (uint64_t)ch;
    term_bound = 1;
    {
        const ui_palette_bundle_t *b = gui_theme_bundle();
        if (b) {
            console_set_palette(b->term_fg, b->term_bg);
        } else {
            console_set_palette(0xE2E8F0U, 0x0B1220U);
        }
    }
    console_set_viewport((uint64_t)cx, (uint64_t)cy, (uint64_t)cw, (uint64_t)ch);
}

void bind_terminal(void) {
    libgui_form_t form;
    int32_t cx;
    int32_t cy;
    int32_t cw;
    int32_t ch;
    uint32_t bg;
    if (widget_fill_form(term_id, &form) != 0) {
        return;
    }
    bg = col_term();
    paint_window_chrome(term_id, "Terminal", bg);
    if (form.minimized) {
        return;
    }
    libgui_form_client_rect(&form, &cx, &cy, &cw, &ch);
    term_cx = (uint64_t)cx;
    term_cy = (uint64_t)cy;
    term_cw = (uint64_t)cw;
    term_ch = (uint64_t)ch;
    term_bound = 1;
    (void)bg;
    {
        const ui_palette_bundle_t *b = gui_theme_bundle();
        if (b) {
            console_set_palette(b->term_fg, b->term_bg);
        } else {
            console_set_palette(0xE2E8F0U, 0x0B1220U);
        }
    }
    console_set_viewport((uint64_t)cx, (uint64_t)cy, (uint64_t)cw, (uint64_t)ch);
    if (clip_on) {
        console_replay_clipped((uint64_t)clip_x, (uint64_t)clip_y, (uint64_t)clip_w, (uint64_t)clip_h);
    } else {
        console_replay_viewport();
    }
}

static void paint_window_chrome_front_priority(int32_t wid, struct gui_window *w, const z_entry_t *order, int32_t idx,
                                               fb_rect_t clip) {
    int32_t prev_ctx;
    (void)order;
    (void)w;
    (void)clip;
    g_f2b_front_limit = idx;
    prev_ctx = paint_win_ctx;
    paint_win_ctx = wid;
    if ((uint32_t)wid == term_id) {
        paint_window_chrome(term_id, "Terminal", col_term());
    } else if ((uint32_t)wid == sys_id) {
        paint_window_chrome(sys_id, "System Monitor", col_panel());
    } else if ((uint32_t)wid == about_id) {
        paint_window_chrome(about_id, "About", col_panel());
    }
    paint_win_ctx = prev_ctx;
}

static void paint_terminal_client_front_priority(struct gui_window *w, const z_entry_t *order, int32_t idx,
                                                fb_rect_t clip) {
    libgui_form_t form;
    int32_t cx;
    int32_t cy;
    int32_t cw;
    int32_t ch;
    int32_t prev_ctx;
    (void)order;
    (void)w;
    (void)clip;
    g_f2b_front_limit = idx;
    if (widget_fill_form(term_id, &form) != 0 || form.minimized) {
        return;
    }
    libgui_form_client_rect(&form, &cx, &cy, &cw, &ch);
    term_cx = (uint64_t)cx;
    term_cy = (uint64_t)cy;
    term_cw = (uint64_t)cw;
    term_ch = (uint64_t)ch;
    term_bound = 1;
    {
        const ui_palette_bundle_t *b = gui_theme_bundle();
        if (b) {
            console_set_palette(b->term_fg, b->term_bg);
        } else {
            console_set_palette(0xE2E8F0U, 0x0B1220U);
        }
    }
    console_set_viewport((uint64_t)cx, (uint64_t)cy, (uint64_t)cw, (uint64_t)ch);
    prev_ctx = paint_win_ctx;
    paint_win_ctx = (int32_t)term_id;
    if (clip_on) {
        console_replay_clipped((uint64_t)clip_x, (uint64_t)clip_y, (uint64_t)clip_w, (uint64_t)clip_h);
    } else {
        console_replay_viewport();
    }
    paint_win_ctx = prev_ctx;
}

static void paint_window_client_front_priority(int32_t wid, struct gui_window *w, const z_entry_t *order, int32_t idx,
                                              fb_rect_t clip) {
    int32_t prev_ctx;
    (void)order;
    (void)w;
    (void)clip;
    g_f2b_front_limit = idx;
    prev_ctx = paint_win_ctx;
    paint_win_ctx = wid;
    if ((uint32_t)wid == sys_id) {
        paint_sysmon(0ULL, 0ULL);
    } else if ((uint32_t)wid == about_id) {
        paint_about();
    }
    paint_win_ctx = prev_ctx;
}

static void paint_top_bar_front_priority(const z_entry_t *order, int32_t win_count, fb_rect_t clip, int32_t force_full) {
    struct framebuffer_info fb = framebuffer_get_info();
    (void)force_full;
    g_f2b_front_limit = win_count;
    if (!span_hits(0, 0, (int32_t)fb.width, (int32_t)DESKTOP_BAR_H, clip.x, clip.y, clip.w, clip.h)) {
        return;
    }
    (void)order;
    paint_top_bar(fb.width);
}

static void paint_dock_front_priority(const z_entry_t *order, int32_t win_count, fb_rect_t clip, int32_t force_full) {
    struct framebuffer_info fb = framebuffer_get_info();
    libgui_taskbar_t bar;
    (void)force_full;
    g_f2b_front_limit = win_count;
    libgui_taskbar_layout(&bar, (int32_t)fb.width, (int32_t)fb.height, (int32_t)DESKTOP_DOCK_H, 40, 8);
    if (!span_hits(bar.x, bar.y, bar.w, bar.h, clip.x, clip.y, clip.w, clip.h)) {
        return;
    }
    (void)order;
    paint_dock(fb.width, fb.height);
}

static void paint_desktop_front_priority(const z_entry_t *order, int32_t win_count, fb_rect_t clip, int32_t force_full) {
    struct framebuffer_info fb = framebuffer_get_info();
    int32_t sw;
    int32_t sh;
    (void)force_full;
    (void)order;
    if (!fb.ready) {
        return;
    }
    sw = (int32_t)fb.width;
    sh = (int32_t)fb.height;
    g_f2b_front_limit = win_count;
    libgui_desktop_set_palette(&desktop_layer, col_desktop(), rgb(30, 41, 59), col_accent());
    if (wallpaper_rect_obscured((uint64_t)clip.x, (uint64_t)clip.y, (uint64_t)clip.w, (uint64_t)clip.h, (uint64_t)sw,
                                (uint64_t)sh)) {
        return;
    }
    fill_span_front_priority(g_f2b_order, win_count, clip.x, clip.y, clip.w, clip.h, clip, col_desktop());
    {
        int32_t gx;
        int32_t gy;
        for (gx = (clip.x / 32) * 32; gx < clip.x + clip.w; gx += 32) {
            if (gx >= clip.x && gx < clip.x + clip.w) {
                fill_span_front_priority(g_f2b_order, win_count, gx, clip.y, 1, clip.h, clip, rgb(30, 41, 59));
            }
        }
        for (gy = (clip.y / 32) * 32; gy < clip.y + clip.h; gy += 32) {
            if (gy >= clip.y && gy < clip.y + clip.h) {
                fill_span_front_priority(g_f2b_order, win_count, clip.x, gy, clip.w, 1, clip, rgb(30, 41, 59));
            }
        }
    }
    (void)sh;
}

void paint_scene_damage_front_to_back(int32_t dx, int32_t dy, int32_t dw, int32_t dh, int32_t force_full) {
    fb_rect_t clip;
    int32_t win_count;
    int32_t idx;
    clip.x = dx;
    clip.y = dy;
    clip.w = dw;
    clip.h = dh;
    win_count = build_front_to_back_order(g_f2b_order, (int32_t)GUI_WINDOW_MAX);
    g_f2b_active = 1;
    for (idx = 0; idx < win_count; idx++) {
        int32_t wid = g_f2b_order[idx].win_id;
        struct gui_window *w = window_slot_active(wid);
        int32_t wh;
        fb_rect_t wrect;
        if (!w || w->minimized) {
            continue;
        }
        wh = window_current_height(w);
        wrect.x = (int32_t)w->x;
        wrect.y = (int32_t)w->y;
        wrect.w = (int32_t)w->w;
        wrect.h = wh;
        if (!ui_rect_overlap(wrect, clip)) {
            continue;
        }
        paint_window_chrome_front_priority(wid, w, g_f2b_order, idx, clip);
        if ((uint32_t)wid == term_id) {
            paint_terminal_client_front_priority(w, g_f2b_order, idx, clip);
        } else {
            paint_window_client_front_priority(wid, w, g_f2b_order, idx, clip);
        }
    }
    paint_top_bar_front_priority(g_f2b_order, win_count, clip, force_full);
    paint_dock_front_priority(g_f2b_order, win_count, clip, force_full);
    paint_desktop_front_priority(g_f2b_order, win_count, clip, force_full);
    g_f2b_active = 0;
    g_f2b_front_limit = 0;
}

void paint_window_occluded(int32_t win_id, int32_t dx, int32_t dy, int32_t dw, int32_t dh) {
    struct gui_window *w = window_slot_active(win_id);
    int32_t prev_ctx;
    (void)dx;
    (void)dy;
    (void)dw;
    (void)dh;
    if (!w) {
        return;
    }
    prev_ctx = paint_win_ctx;
    paint_win_ctx = win_id;
    if ((uint32_t)win_id == term_id) {
        bind_terminal();
    } else if ((uint32_t)win_id == sys_id) {
        paint_sysmon(0ULL, 0ULL);
    } else if ((uint32_t)win_id == about_id) {
        paint_about();
    }
    paint_win_ctx = prev_ctx;
}

void paint_damage_span_ex(int32_t dx, int32_t dy, int32_t dw, int32_t dh, int32_t force_full) {
    struct framebuffer_info fb = framebuffer_get_info();
    if (!fb.ready || dw <= 0 || dh <= 0) {
        return;
    }
    clip_on = 1;
    clip_x = dx;
    clip_y = dy;
    clip_w = dw;
    clip_h = dh;
    paint_scene_damage_front_to_back(dx, dy, dw, dh, force_full);
    clip_on = 0;
}

void paint_damage_span(int32_t dx, int32_t dy, int32_t dw, int32_t dh) {
    paint_damage_span_ex(dx, dy, dw, dh, 0);
}

void layout_windows(uint64_t sw, uint64_t sh) {
    uint64_t term_w;
    uint64_t term_h;
    uint64_t sys_w;
    uint64_t y0 = DESKTOP_BAR_H + 12ULL;
    uint64_t x0 = 16ULL;
    if (sw < 200ULL) {
        sw = 200ULL;
    }
    if (sh < 160ULL) {
        sh = 160ULL;
    }
    term_w = (sw * 2ULL) / 3ULL;
    if (term_w < 180ULL) {
        term_w = sw > 40ULL ? sw - 40ULL : sw;
    }
    if (term_w + 40ULL > sw) {
        term_w = sw > 40ULL ? sw - 40ULL : sw;
    }
    term_h = sh > y0 + DESKTOP_DOCK_H + 48ULL ? sh - y0 - DESKTOP_DOCK_H - 32ULL : 80ULL;
    sys_w = sw > term_w + 48ULL ? sw - term_w - 48ULL : 120ULL;
    widget_reset();
    if (widget_window_open(x0, y0, term_w, term_h) == 0) {
        term_id = 0U;
    }
    if (widget_window_open(x0 + term_w + 12ULL, y0, sys_w, term_h) == 0) {
        sys_id = 1U;
    }
    about_id = 0xFFFFFFFFU;
    (void)widget_focus_set(term_id);
    (void)widget_raise(term_id);
}
