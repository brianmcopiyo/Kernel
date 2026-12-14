#include "button.h"
#include "fill.h"

int libgui_button_hit(const libgui_button_t *btn, int32_t px, int32_t py) {
    if (btn == 0) {
        return 0;
    }
    return libgui_rect_contains_point(btn->box, px, py);
}

void libgui_button_paint(const libgui_button_t *btn, int32_t dx, int32_t dy, int32_t dw, int32_t dh) {
    if (btn == 0 || btn->box.w <= 0 || btn->box.h <= 0) {
        return;
    }
    libgui_fill_clipped(btn->box.x, btn->box.y, btn->box.w, btn->box.h, dx, dy, dw, dh, btn->fill_color);
    libgui_fill_clipped(btn->box.x, btn->box.y, btn->box.w, 1, dx, dy, dw, dh, btn->border_color);
    libgui_fill_clipped(btn->box.x, btn->box.y + btn->box.h - 1, btn->box.w, 1, dx, dy, dw, dh, btn->border_color);
    libgui_fill_clipped(btn->box.x, btn->box.y, 1, btn->box.h, dx, dy, dw, dh, btn->border_color);
    libgui_fill_clipped(btn->box.x + btn->box.w - 1, btn->box.y, 1, btn->box.h, dx, dy, dw, dh, btn->border_color);
}

libgui_rect_t libgui_button_layout_next(int32_t *cursor_x, int32_t y, int32_t width, int32_t height, int32_t gap,
                                        libgui_rect_t bar_bounds, int32_t pad) {
    libgui_rect_t cand;
    libgui_rect_t out;
    int32_t cx;
    if (cursor_x == 0) {
        out.x = 0;
        out.y = 0;
        out.w = 0;
        out.h = 0;
        return out;
    }
    cx = *cursor_x;
    cand.x = cx;
    cand.y = y;
    cand.w = width;
    cand.h = height;
    out = libgui_rect_clamp_inside(cand, bar_bounds, pad);
    *cursor_x = out.x + out.w + gap;
    return out;
}
