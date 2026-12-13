#include "widget_internal.h"

struct gui_window windows[GUI_WINDOW_MAX];
uint32_t window_count;
uint32_t focus_id;
uint32_t z_top;

uint64_t snap_axis(uint64_t value, uint64_t step) {
    if (step == 0ULL) {
        return value;
    }
    return (value / step) * step;
}

uint64_t window_height(const struct gui_window *win) {
    if (!win) {
        return 0ULL;
    }
    if (win->minimized) {
        return GUI_TITLE_PX + 2ULL;
    }
    return win->h;
}

void widget_reset(void) {
    uint32_t i;
    window_count = 0U;
    focus_id = 0U;
    z_top = 0U;
    for (i = 0U; i < GUI_WINDOW_MAX; i++) {
        windows[i].used = 0U;
        windows[i].focused = 0U;
        windows[i].minimized = 0U;
        windows[i].maximized = 0U;
        windows[i].z = 0U;
        windows[i].x = 0ULL;
        windows[i].y = 0ULL;
        windows[i].w = 0ULL;
        windows[i].h = 0ULL;
        windows[i].rest_x = 0ULL;
        windows[i].rest_y = 0ULL;
        windows[i].rest_w = 0ULL;
        windows[i].rest_h = 0ULL;
    }
}

uint32_t widget_window_count(void) {
    return window_count;
}

int widget_window_rect(uint32_t id, uint64_t *x, uint64_t *y, uint64_t *w, uint64_t *h) {
    if (id >= GUI_WINDOW_MAX || windows[id].used == 0U) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    if (x != 0) {
        *x = windows[id].x;
    }
    if (y != 0) {
        *y = windows[id].y;
    }
    if (w != 0) {
        *w = windows[id].w;
    }
    if (h != 0) {
        *h = window_height(&windows[id]);
    }
    gui_set_status(GUI_STATUS_OK);
    return 0;
}

int widget_fill_form(uint32_t id, libgui_form_t *form) {
    if (!form || id >= GUI_WINDOW_MAX || windows[id].used == 0U) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    libgui_form_init(form, (int32_t)windows[id].x, (int32_t)windows[id].y, (int32_t)windows[id].w,
                     (int32_t)windows[id].h, (int32_t)GUI_TITLE_PX);
    form->focused = windows[id].focused ? 1 : 0;
    form->minimized = windows[id].minimized ? 1 : 0;
    form->maximized = windows[id].maximized ? 1 : 0;
    gui_set_status(GUI_STATUS_OK);
    return 0;
}

uint32_t widget_focus(void) {
    return focus_id;
}

int widget_focus_set(uint32_t id) {
    uint32_t i;
    if (id >= GUI_WINDOW_MAX || windows[id].used == 0U) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    for (i = 0U; i < GUI_WINDOW_MAX; i++) {
        windows[i].focused = 0U;
    }
    windows[id].focused = 1U;
    focus_id = id;
    gui_set_status(GUI_STATUS_OK);
    return 0;
}

int widget_window_open(uint64_t x, uint64_t y, uint64_t w, uint64_t h) {
    uint32_t i;
    struct gui_rect req;
    struct gui_rect hit;
    uint64_t sw;
    uint64_t sh;
    surface_extent(&sw, &sh, 0, 0);
    req.x = x;
    req.y = y;
    req.w = w;
    req.h = h;
    hit.x = 0ULL;
    hit.y = 0ULL;
    hit.w = sw;
    hit.h = sh;
    if (!surface_intersect(req, hit, &hit) || hit.w < 16ULL ||
        hit.h < (GUI_TITLE_PX + GUI_STATUS_PX + 8ULL)) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    for (i = 0U; i < GUI_WINDOW_MAX; i++) {
        if (windows[i].used == 0U) {
            windows[i].used = 1U;
            windows[i].minimized = 0U;
            windows[i].maximized = 0U;
            windows[i].x = hit.x;
            windows[i].y = hit.y;
            windows[i].w = hit.w;
            windows[i].h = hit.h;
            windows[i].rest_x = hit.x;
            windows[i].rest_y = hit.y;
            windows[i].rest_w = hit.w;
            windows[i].rest_h = hit.h;
            if (z_top < 0x7FFFFFF0U) {
                z_top = z_top + 1U;
            } else {
                z_top = (uint32_t)GUI_WINDOW_MAX * 10U;
            }
            windows[i].z = z_top;
            window_count = window_count + 1U;
            (void)surface_damage(hit.x, hit.y, hit.w, hit.h);
            if (widget_focus_set(i) != 0) {
                return -1;
            }
            window_focus_and_raise_clean((int32_t)i);
            return 0;
        }
    }
    gui_set_status(GUI_STATUS_FULL);
    return -1;
}

int widget_panel_draw(uint32_t id) {
    uint64_t y1;
    uint64_t gx;
    uint64_t gy;
    uint64_t adv;
    uint64_t lead;
    uint64_t h;
    const struct gui_palette *pal = gui_palette();
    uint32_t title;
    uint32_t client;
    uint32_t status;
    uint32_t frame;
    uint32_t text;
    if (id >= GUI_WINDOW_MAX || windows[id].used == 0U) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    title = pal ? pal->title : GUI_COLOR_TITLE;
    client = pal ? pal->client : GUI_COLOR_CLIENT;
    status = pal ? pal->status : GUI_COLOR_STATUS;
    frame = pal ? pal->frame : GUI_COLOR_FRAME;
    text = pal ? pal->text : GUI_COLOR_TEXT;
    h = window_height(&windows[id]);
    if (windows[id].y > (~0ULL - h)) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    y1 = windows[id].y + h;
    if (windows[id].minimized) {
        if (surface_fill(windows[id].x, windows[id].y, windows[id].w, h, title) != 0) {
            return -1;
        }
        return surface_border(windows[id].x, windows[id].y, windows[id].w, h,
                              windows[id].focused ? (pal ? pal->accent : GUI_COLOR_ACCENT) : frame);
    }
    if (surface_fill(windows[id].x, windows[id].y, windows[id].w, windows[id].h, client) != 0) {
        return -1;
    }
    if (surface_fill(windows[id].x, windows[id].y, windows[id].w, GUI_TITLE_PX, title) != 0) {
        return -1;
    }
    if (surface_fill(windows[id].x, y1 - GUI_STATUS_PX, windows[id].w, GUI_STATUS_PX, status) != 0) {
        return -1;
    }
    if (surface_border(windows[id].x, windows[id].y, windows[id].w, windows[id].h,
                       windows[id].focused ? (pal ? pal->accent : GUI_COLOR_ACCENT) : frame) != 0) {
        return -1;
    }
    adv = textmetric_char_adv();
    lead = textmetric_line_leading();
    gx = snap_axis(windows[id].x + 4ULL, adv == 0ULL ? 1ULL : adv);
    gy = snap_axis(windows[id].y + 2ULL, lead == 0ULL ? 1ULL : lead);
    if (surface_in_bounds(gx, gy)) {
        spinlock_acquire(&gpu_lock);
        font_draw_glyph(gx, gy, 'W', text, title);
        spinlock_release(&gpu_lock);
        (void)font_scanline_offset(gx, gy, textmetric_pitch(), textmetric_bpp());
    }
    gui_set_status(GUI_STATUS_OK);
    return 0;
}

int widget_meter(uint32_t id, uint32_t percent) {
    uint64_t bar_x;
    uint64_t bar_y;
    uint64_t bar_w;
    uint64_t bar_h;
    uint64_t fill_w;
    const struct gui_palette *pal = gui_palette();
    if (id >= GUI_WINDOW_MAX || windows[id].used == 0U || percent > 100U || windows[id].minimized) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    bar_x = windows[id].x + 4ULL;
    bar_y = windows[id].y + windows[id].h - GUI_STATUS_PX + 4ULL;
    bar_w = windows[id].w > 8ULL ? windows[id].w - 8ULL : 1ULL;
    bar_h = 4ULL;
    if (bar_w > (~0ULL / 100ULL)) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    fill_w = (bar_w * (uint64_t)percent) / 100ULL;
    if (fill_w == 0ULL && percent > 0U) {
        fill_w = 1ULL;
    }
    if (fill_w > bar_w) {
        fill_w = bar_w;
    }
    if (surface_fill(bar_x, bar_y, bar_w, bar_h, pal ? pal->frame : GUI_COLOR_FRAME) != 0) {
        return -1;
    }
    if (fill_w > 0ULL && surface_fill(bar_x, bar_y, fill_w, bar_h, pal ? pal->meter : GUI_COLOR_METER) != 0) {
        return -1;
    }
    gui_set_status(GUI_STATUS_OK);
    return 0;
}

