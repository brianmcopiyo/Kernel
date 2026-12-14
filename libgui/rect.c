#include "rect.h"

int32_t libgui_i32_min(int32_t a, int32_t b) {
    return a < b ? a : b;
}

int32_t libgui_i32_max(int32_t a, int32_t b) {
    return a > b ? a : b;
}

int32_t libgui_i32_clamp(int32_t v, int32_t lo, int32_t hi) {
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

int libgui_rect_overlap(libgui_rect_t a, libgui_rect_t b) {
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

int libgui_rect_contains_point(libgui_rect_t r, int32_t px, int32_t py) {
    if (r.w <= 0 || r.h <= 0) {
        return 0;
    }
    return (px >= r.x && px < r.x + r.w && py >= r.y && py < r.y + r.h) ? 1 : 0;
}

int libgui_rect_intersect(libgui_rect_t a, libgui_rect_t b, libgui_rect_t *out) {
    int32_t x0;
    int32_t y0;
    int32_t x1;
    int32_t y1;
    if (out == 0) {
        return 0;
    }
    x0 = libgui_i32_max(a.x, b.x);
    y0 = libgui_i32_max(a.y, b.y);
    x1 = libgui_i32_min(a.x + a.w, b.x + b.w);
    y1 = libgui_i32_min(a.y + a.h, b.y + b.h);
    if (x1 <= x0 || y1 <= y0) {
        out->x = 0;
        out->y = 0;
        out->w = 0;
        out->h = 0;
        return 0;
    }
    out->x = x0;
    out->y = y0;
    out->w = x1 - x0;
    out->h = y1 - y0;
    return 1;
}

libgui_rect_t libgui_rect_clamp_inside(libgui_rect_t box, libgui_rect_t bounds, int32_t pad) {
    libgui_rect_t out;
    int32_t min_x = bounds.x + pad;
    int32_t max_x = bounds.x + bounds.w - pad;
    int32_t cx = box.x < min_x ? min_x : box.x;
    int32_t cw = box.w > 16 ? box.w : 16;
    if (cx + cw > max_x) {
        cw = max_x - cx;
    }
    if (cw < 0) {
        cw = 0;
    }
    out.x = cx;
    out.y = box.y;
    out.w = cw;
    out.h = box.h;
    return out;
}
