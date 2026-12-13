#include "form.h"
#include "bridge.h"

static int32_t form_occlude_win = -1;

void paint_span_unoccluded(int32_t win_id, int32_t rx, int32_t ry, int32_t rw, int32_t rh, int32_t dx, int32_t dy,
                           int32_t dw, int32_t dh, uint32_t color);

void libgui_form_set_occlude_win(int32_t win_id) {
    form_occlude_win = win_id;
}

static int32_t fm_min_i32(int32_t a, int32_t b) {
    return a < b ? a : b;
}

static int32_t fm_max_i32(int32_t a, int32_t b) {
    return a > b ? a : b;
}

static void fm_fill_clipped(int32_t rx, int32_t ry, int32_t rw, int32_t rh, int32_t dx, int32_t dy, int32_t dw,
                            int32_t dh, uint32_t color) {
    if (form_occlude_win >= 0) {
        paint_span_unoccluded(form_occlude_win, rx, ry, rw, rh, dx, dy, dw, dh, color);
        return;
    }
    {
        int32_t x0 = fm_max_i32(rx, dx);
        int32_t y0 = fm_max_i32(ry, dy);
        int32_t x1 = fm_min_i32(rx + rw, dx + dw);
        int32_t y1 = fm_min_i32(ry + rh, dy + dh);
        if (x1 > x0 && y1 > y0) {
            (void)libgui_surface_fill((uint64_t)x0, (uint64_t)y0, (uint64_t)(x1 - x0), (uint64_t)(y1 - y0), color);
        }
    }
}

static int32_t form_effective_h(const libgui_form_t *form) {
    int32_t th;
    if (!form) {
        return 0;
    }
    th = form->title_h > 0 ? form->title_h : 26;
    if (form->minimized) {
        return th + form->border_px * 2;
    }
    return form->h > th + form->border_px * 2 ? form->h : th + form->border_px * 2;
}

void libgui_form_init(libgui_form_t *form, int32_t x, int32_t y, int32_t w, int32_t h, int32_t title_h) {
    if (!form) {
        return;
    }
    form->x = x;
    form->y = y;
    form->w = w > 32 ? w : 32;
    form->h = h > 32 ? h : 32;
    form->title_h = title_h > 0 ? title_h : 26;
    form->border_px = 1;
    form->resize_px = 8;
    form->focused = 0;
    form->minimized = 0;
    form->maximized = 0;
    form->title_color = 0x1e293bU;
    form->border_color = 0x475569U;
    form->client_color = 0x0b1220U;
    form->close_color = 0xef4444U;
    form->max_color = 0x22c55eU;
    form->min_color = 0xeab308U;
}

void libgui_form_paint_damaged(const libgui_form_t *form, int32_t dx, int32_t dy, int32_t dw, int32_t dh) {
    int32_t eh;
    int32_t b;
    int32_t th;
    int32_t btn_y;
    int32_t close_x;
    int32_t max_x;
    int32_t min_x;
    int32_t cy;
    int32_t ch;
    if (!form || form->w <= 0 || dw <= 0 || dh <= 0) {
        return;
    }
    eh = form_effective_h(form);
    b = form->border_px > 0 ? form->border_px : 1;
    th = form->title_h > 0 ? form->title_h : 26;
    fm_fill_clipped(form->x, form->y, form->w, b, dx, dy, dw, dh, form->border_color);
    fm_fill_clipped(form->x, form->y + eh - b, form->w, b, dx, dy, dw, dh, form->border_color);
    fm_fill_clipped(form->x, form->y, b, eh, dx, dy, dw, dh, form->border_color);
    fm_fill_clipped(form->x + form->w - b, form->y, b, eh, dx, dy, dw, dh, form->border_color);
    fm_fill_clipped(form->x + b, form->y + b, form->w - b * 2, th, dx, dy, dw, dh, form->title_color);
    btn_y = form->y + b + (th - 10) / 2;
    close_x = form->x + form->w - b - 16;
    max_x = close_x - 14;
    min_x = max_x - 14;
    fm_fill_clipped(close_x, btn_y, 10, 10, dx, dy, dw, dh, form->close_color);
    fm_fill_clipped(max_x, btn_y, 10, 10, dx, dy, dw, dh, form->max_color);
    fm_fill_clipped(min_x, btn_y, 10, 10, dx, dy, dw, dh, form->min_color);
    if (!form->minimized) {
        cy = form->y + b + th;
        ch = eh - b * 2 - th;
        if (ch > 0) {
            fm_fill_clipped(form->x + b, cy, form->w - b * 2, ch, dx, dy, dw, dh, form->client_color);
        }
    }
}

int libgui_form_hit(const libgui_form_t *form, int32_t px, int32_t py) {
    int32_t eh;
    int32_t b;
    int32_t th;
    int32_t btn_y;
    int32_t close_x;
    int32_t max_x;
    int32_t min_x;
    int32_t rz;
    if (!form) {
        return LIBGUI_FORM_HIT_NONE;
    }
    eh = form_effective_h(form);
    if (px < form->x || py < form->y || px >= form->x + form->w || py >= form->y + eh) {
        return LIBGUI_FORM_HIT_NONE;
    }
    b = form->border_px > 0 ? form->border_px : 1;
    th = form->title_h > 0 ? form->title_h : 26;
    btn_y = form->y + b + (th - 10) / 2;
    close_x = form->x + form->w - b - 16;
    max_x = close_x - 14;
    min_x = max_x - 14;
    if (py >= btn_y && py < btn_y + 10) {
        if (px >= close_x && px < close_x + 10) {
            return LIBGUI_FORM_HIT_CLOSE;
        }
        if (px >= max_x && px < max_x + 10) {
            return LIBGUI_FORM_HIT_MAX;
        }
        if (px >= min_x && px < min_x + 10) {
            return LIBGUI_FORM_HIT_MIN;
        }
    }
    if (py >= form->y + b && py < form->y + b + th && px >= form->x + b && px < form->x + form->w - b) {
        return LIBGUI_FORM_HIT_TITLE;
    }
    if (!form->minimized) {
        rz = form->resize_px > 0 ? form->resize_px : 8;
        if (px >= form->x + form->w - rz && py >= form->y + eh - rz) {
            return LIBGUI_FORM_HIT_RESIZE;
        }
        if (px >= form->x + b && px < form->x + form->w - b && py >= form->y + b + th && py < form->y + eh - b) {
            return LIBGUI_FORM_HIT_CLIENT;
        }
    }
    return LIBGUI_FORM_HIT_NONE;
}

void libgui_form_client_rect(const libgui_form_t *form, int32_t *out_x, int32_t *out_y, int32_t *out_w, int32_t *out_h) {
    int32_t eh;
    int32_t b;
    int32_t th;
    int32_t cx;
    int32_t cy;
    int32_t cw;
    int32_t ch;
    if (!form) {
        return;
    }
    eh = form_effective_h(form);
    b = form->border_px > 0 ? form->border_px : 1;
    th = form->title_h > 0 ? form->title_h : 26;
    cx = form->x + b;
    cy = form->y + b + th;
    cw = form->w - b * 2;
    ch = form->minimized ? 0 : (eh - b * 2 - th);
    if (cw < 0) {
        cw = 0;
    }
    if (ch < 0) {
        ch = 0;
    }
    if (out_x) {
        *out_x = cx;
    }
    if (out_y) {
        *out_y = cy;
    }
    if (out_w) {
        *out_w = cw;
    }
    if (out_h) {
        *out_h = ch;
    }
}
