#include "internal.h"

uint32_t max_u32(uint32_t a, uint32_t b) {
    return a > b ? a : b;
}

uint32_t min_u32(uint32_t a, uint32_t b) {
    return a < b ? a : b;
}

int rect_end(uint32_t origin, uint32_t length, uint32_t *out) {
    if (length == 0U || out == 0) {
        return 0;
    }
    if (!variant_span32_ok(origin, length)) {
        return 0;
    }
    *out = origin + length;
    return 1;
}

int intersect_rect(struct gui32_rect a, struct gui32_rect b, struct gui32_rect *out) {
    uint32_t ax1;
    uint32_t ay1;
    uint32_t bx1;
    uint32_t by1;
    uint32_t x0;
    uint32_t y0;
    uint32_t x1;
    uint32_t y1;
    if (!out || !rect_end(a.x, a.w, &ax1) || !rect_end(a.y, a.h, &ay1) ||
        !rect_end(b.x, b.w, &bx1) || !rect_end(b.y, b.h, &by1)) {
        return 0;
    }
    x0 = max_u32(a.x, b.x);
    y0 = max_u32(a.y, b.y);
    x1 = min_u32(ax1, bx1);
    y1 = min_u32(ay1, by1);
    if (x1 <= x0 || y1 <= y0) {
        return 0;
    }
    out->x = x0;
    out->y = y0;
    out->w = x1 - x0;
    out->h = y1 - y0;
    return 1;
}

struct gui32_rect surface_rect(void) {
    struct gui32_rect r;
    r.x = 0U;
    r.y = 0U;
    r.w = fb32_width();
    r.h = fb32_height();
    return r;
}

struct gui32_rect current_clip(void) {
    if (clip_depth == 0U) {
        return surface_rect();
    }
    return clip_stack[clip_depth - 1U];
}

int apply_fb_clip(struct gui32_rect r) {
    uint32_t x1;
    uint32_t y1;
    if (!rect_end(r.x, r.w, &x1) || !rect_end(r.y, r.h, &y1)) {
        return 0;
    }
    return fb32_set_clip(r.x, r.y, x1, y1) == 0;
}

int rects_overlap(struct gui32_rect a, struct gui32_rect b) {
    struct gui32_rect t;
    return intersect_rect(a, b, &t);
}

int rects_mergeable(struct gui32_rect a, struct gui32_rect b) {
    uint32_t ax1;
    uint32_t ay1;
    uint32_t bx1;
    uint32_t by1;
    if (rects_overlap(a, b)) {
        return 1;
    }
    if (!rect_end(a.x, a.w, &ax1) || !rect_end(a.y, a.h, &ay1) ||
        !rect_end(b.x, b.w, &bx1) || !rect_end(b.y, b.h, &by1)) {
        return 0;
    }
    if (ax1 == b.x || bx1 == a.x) {
        return (ay1 > b.y && by1 > a.y) ? 1 : 0;
    }
    if (ay1 == b.y || by1 == a.y) {
        return (ax1 > b.x && bx1 > a.x) ? 1 : 0;
    }
    return 0;
}

void merge_into(struct gui32_rect *dst, struct gui32_rect src) {
    uint32_t dx1;
    uint32_t dy1;
    uint32_t sx1;
    uint32_t sy1;
    if (!dst || !rect_end(dst->x, dst->w, &dx1) || !rect_end(dst->y, dst->h, &dy1) ||
        !rect_end(src.x, src.w, &sx1) || !rect_end(src.y, src.h, &sy1)) {
        return;
    }
    dst->x = min_u32(dst->x, src.x);
    dst->y = min_u32(dst->y, src.y);
    dst->w = max_u32(dx1, sx1) - dst->x;
    dst->h = max_u32(dy1, sy1) - dst->y;
}

int priv_ok(void) {
    if (priv32_is_user()) {
        last_status = GUI32_STATUS_RANGE;
        return 0;
    }
    return 1;
}

void apply_theme(uint32_t theme) {
    theme_id = theme;
    if (theme == GUI32_THEME_LIGHT) {
        palette.frame = 0x00B0B8C0U;
        palette.title = 0x00E6EDF3U;
        palette.client = 0x00F4F6F8U;
        palette.accent = 0x002A6FDBU;
        palette.status = 0x00D0D6DCU;
        palette.meter = 0x0026A269U;
        palette.text = 0x00141820U;
        palette.button = 0x00D8DEE4U;
        palette.hover = 0x00C4CCD4U;
        palette.active = 0x002A6FDBU;
        return;
    }
    if (theme == GUI32_THEME_HIGH) {
        palette.frame = 0x00FFFF00U;
        palette.title = 0x00000000U;
        palette.client = 0x00000000U;
        palette.accent = 0x00FFFFFFU;
        palette.status = 0x00000000U;
        palette.meter = 0x00FFFF00U;
        palette.text = 0x00FFFFFFU;
        palette.button = 0x00000000U;
        palette.hover = 0x00FFFF00U;
        palette.active = 0x00FFFFFFU;
        return;
    }
    theme_id = GUI32_THEME_DARK;
    palette.frame = GUI32_COLOR_FRAME;
    palette.title = GUI32_COLOR_TITLE;
    palette.client = GUI32_COLOR_CLIENT;
    palette.accent = GUI32_COLOR_ACCENT;
    palette.status = GUI32_COLOR_STATUS;
    palette.meter = GUI32_COLOR_METER;
    palette.text = GUI32_COLOR_TEXT;
    palette.button = GUI32_COLOR_BUTTON;
    palette.hover = GUI32_COLOR_HOVER;
    palette.active = GUI32_COLOR_ACTIVE;
}

int damage_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
    struct gui32_rect req;
    struct gui32_rect hit;
    uint32_t i;
    if (damage_full != 0U) {
        return 0;
    }
    req.x = x;
    req.y = y;
    req.w = w;
    req.h = h;
    if (!intersect_rect(req, surface_rect(), &hit)) {
        return -1;
    }
    for (i = 0U; i < dirty_count; i++) {
        if (rects_mergeable(dirty_list[i], hit)) {
            merge_into(&dirty_list[i], hit);
            return 0;
        }
    }
    if (dirty_count >= GUI32_DIRTY_MAX) {
        dirty_list[0] = surface_rect();
        dirty_count = 1U;
        damage_full = 1U;
        return 0;
    }
    dirty_list[dirty_count] = hit;
    dirty_count = dirty_count + 1U;
    return 0;
}

int damage_add_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
    return damage_rect(x, y, w, h);
}

int damage_add_span(uint32_t x, uint32_t y, uint32_t w) {
    return damage_rect(x, y, w, 1U);
}

void damage_clear(void) {
    dirty_count = 0U;
    damage_full = 0U;
}

void damage_begin(void) {
    damage_clip = 1U;
}

void damage_end(void) {
    damage_clip = 0U;
    damage_clear();
}

uint32_t window_height(const struct gui32_window *win) {
    if (!win) {
        return 0U;
    }
    if (win->minimized) {
        return GUI32_TITLE_PX + 2U;
    }
    return win->h;
}

void restore_cursor(void) {
    uint32_t i;
    uint32_t row;
    uint32_t col;
    if (cursor_saved == 0U) {
        return;
    }
    i = 0U;
    for (row = 0U; row < GUI32_CURSOR_H; row++) {
        for (col = 0U; col < GUI32_CURSOR_W; col++) {
            uint32_t x = saved_px + col;
            uint32_t y = saved_py + row;
            (void)fb32_pixel_offset(x, y);
            (void)fb32_put_pixel(x, y, cursor_color[i]);
            i++;
        }
    }
    cursor_saved = 0U;
}

void save_cursor(void) {
    uint32_t i;
    uint32_t row;
    uint32_t col;
    i = 0U;
    for (row = 0U; row < GUI32_CURSOR_H; row++) {
        for (col = 0U; col < GUI32_CURSOR_W; col++) {
            uint32_t x = cursor_px + col;
            uint32_t y = cursor_py + row;
            cursor_off[i] = fb32_pixel_offset(x, y);
            cursor_color[i] = fb32_get_pixel(x, y);
            i++;
        }
    }
    saved_px = cursor_px;
    saved_py = cursor_py;
    cursor_saved = 1U;
}

void draw_cursor(void) {
    uint32_t row;
    uint32_t col;
    if (cursor_on == 0U) {
        return;
    }
    if (cursor_saved != 0U) {
        return;
    }
    save_cursor();
    for (row = 0U; row < GUI32_CURSOR_H; row++) {
        for (col = 0U; col < GUI32_CURSOR_W; col++) {
            uint32_t on = 0U;
            if (col == 0U || row == col) {
                on = 1U;
            }
            if (on) {
                (void)fb32_put_pixel(cursor_px + col, cursor_py + row, palette.accent);
            }
        }
    }
}
