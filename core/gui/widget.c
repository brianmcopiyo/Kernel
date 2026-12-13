#include "widget.h"
#include "surface.h"
#include "theme.h"
#include "../textmetric.h"
#include "../smp.h"
#include "../../drivers/gpu/font.h"

extern spinlock_t gpu_lock;

struct gui_window {
    uint32_t used;
    uint32_t focused;
    uint32_t minimized;
    uint32_t maximized;
    uint32_t z;
    uint64_t x;
    uint64_t y;
    uint64_t w;
    uint64_t h;
    uint64_t rest_x;
    uint64_t rest_y;
    uint64_t rest_w;
    uint64_t rest_h;
};

static struct gui_window windows[GUI_WINDOW_MAX];
static uint32_t window_count;
static uint32_t focus_id;
static uint32_t z_top;

static uint64_t snap_axis(uint64_t value, uint64_t step) {
    if (step == 0ULL) {
        return value;
    }
    return (value / step) * step;
}

static uint64_t window_height(const struct gui_window *win) {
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
            if (z_top < 0xFFFFFFFFU) {
                z_top = z_top + 1U;
            }
            windows[i].z = z_top;
            window_count = window_count + 1U;
            (void)surface_damage(hit.x, hit.y, hit.w, hit.h);
            return widget_focus_set(i);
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

int widget_button(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint32_t state) {
    const struct gui_palette *pal = gui_palette();
    uint32_t fill;
    uint32_t border;
    if (pal == 0) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    if (state == GUI_BTN_DISABLED) {
        fill = pal->frame;
    } else if (state == GUI_BTN_ACTIVE) {
        fill = pal->active;
    } else if (state == GUI_BTN_HOVER) {
        fill = pal->hover;
    } else if (state == GUI_BTN_FOCUS) {
        fill = pal->accent;
    } else {
        fill = pal->button;
    }
    border = (state == GUI_BTN_FOCUS || state == GUI_BTN_ACTIVE) ? pal->accent : pal->frame;
    if (surface_fill(x, y, w, h, fill) != 0) {
        return -1;
    }
    return surface_border(x, y, w, h, border);
}

int widget_label(uint64_t x, uint64_t y, char glyph) {
    uint64_t gx;
    uint64_t gy;
    uint64_t adv;
    uint64_t lead;
    const struct gui_palette *pal = gui_palette();
    adv = textmetric_char_adv();
    lead = textmetric_line_leading();
    gx = snap_axis(x, adv == 0ULL ? 1ULL : adv);
    gy = snap_axis(y, lead == 0ULL ? 1ULL : lead);
    if (!surface_in_bounds(gx, gy)) {
        gui_set_status(GUI_STATUS_CLIP);
        return -1;
    }
    spinlock_acquire(&gpu_lock);
    font_draw_glyph(gx, gy, glyph, pal ? pal->text : GUI_COLOR_TEXT, pal ? pal->client : GUI_COLOR_CLIENT);
    spinlock_release(&gpu_lock);
    gui_set_status(GUI_STATUS_OK);
    return 0;
}

int widget_divider(uint64_t x, uint64_t y, uint64_t length, uint32_t vertical) {
    const struct gui_palette *pal = gui_palette();
    uint32_t color = pal ? pal->frame : GUI_COLOR_FRAME;
    if (length == 0ULL) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    if (vertical) {
        return surface_fill(x, y, GUI_BORDER_PX, length, color);
    }
    return surface_fill(x, y, length, GUI_BORDER_PX, color);
}

int widget_scrollbar(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint32_t orient, uint32_t value, uint32_t maximum) {
    const struct gui_palette *pal = gui_palette();
    uint64_t track;
    uint64_t thumb;
    uint64_t pos;
    if (w < 4ULL || h < 4ULL || value > maximum || maximum == 0U) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    if (surface_fill(x, y, w, h, pal ? pal->status : GUI_COLOR_STATUS) != 0) {
        return -1;
    }
    track = (orient == GUI_SCROLL_HORIZ) ? (w > 4ULL ? w - 4ULL : 1ULL) : (h > 4ULL ? h - 4ULL : 1ULL);
    thumb = track / 4ULL;
    if (thumb == 0ULL) {
        thumb = 1ULL;
    }
    if (thumb > track) {
        thumb = track;
    }
    pos = ((track - thumb) * (uint64_t)value) / (uint64_t)maximum;
    if (orient == GUI_SCROLL_HORIZ) {
        return surface_fill(x + 2ULL + pos, y + 1ULL, thumb, h > 2ULL ? h - 2ULL : 1ULL,
                            pal ? pal->accent : GUI_COLOR_ACCENT);
    }
    return surface_fill(x + 1ULL, y + 2ULL + pos, w > 2ULL ? w - 2ULL : 1ULL, thumb,
                        pal ? pal->accent : GUI_COLOR_ACCENT);
}

int widget_viewport(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint32_t scroll) {
    const struct gui_palette *pal = gui_palette();
    if (w < 12ULL || h < 12ULL) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    if (compositor_clip_push(x, y, w, h) != 0) {
        return -1;
    }
    if (surface_fill(x, y, w, h, pal ? pal->client : GUI_COLOR_CLIENT) != 0) {
        (void)compositor_clip_pop();
        return -1;
    }
    if (widget_scrollbar(x + w - 8ULL, y, 8ULL, h, GUI_SCROLL_VERT, scroll, 100U) != 0) {
        (void)compositor_clip_pop();
        return -1;
    }
    return compositor_clip_pop();
}

int widget_split(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint32_t orient, uint64_t split_at) {
    const struct gui_palette *pal = gui_palette();
    uint32_t color = pal ? pal->frame : GUI_COLOR_FRAME;
    if (orient == GUI_SPLIT_VERT) {
        if (split_at >= h) {
            gui_set_status(GUI_STATUS_RANGE);
            return -1;
        }
        return surface_fill(x, y + split_at, w, GUI_BORDER_PX, color);
    }
    if (split_at >= w) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    return surface_fill(x + split_at, y, GUI_BORDER_PX, h, color);
}

int widget_raise(uint32_t id) {
    if (id >= GUI_WINDOW_MAX || windows[id].used == 0U) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    if (z_top < 0xFFFFFFFFU) {
        z_top = z_top + 1U;
    }
    windows[id].z = z_top;
    (void)surface_damage(windows[id].x, windows[id].y, windows[id].w, window_height(&windows[id]));
    return widget_focus_set(id);
}

int widget_lower(uint32_t id) {
    if (id >= GUI_WINDOW_MAX || windows[id].used == 0U) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    windows[id].z = 0U;
    (void)surface_damage(windows[id].x, windows[id].y, windows[id].w, window_height(&windows[id]));
    gui_set_status(GUI_STATUS_OK);
    return 0;
}

int widget_cycle_focus(void) {
    uint32_t n;
    uint32_t i;
    if (window_count == 0U) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    for (n = 0U; n < GUI_WINDOW_MAX; n++) {
        i = (focus_id + 1U + n) % GUI_WINDOW_MAX;
        if (windows[i].used) {
            return widget_raise(i);
        }
    }
    gui_set_status(GUI_STATUS_RANGE);
    return -1;
}

uint32_t widget_hit_test(uint64_t x, uint64_t y, uint32_t *out_id) {
    uint32_t best = GUI_WINDOW_MAX;
    uint32_t best_z = 0U;
    uint32_t i;
    uint32_t found = 0U;
    if (out_id) {
        *out_id = GUI_WINDOW_MAX;
    }
    for (i = 0U; i < GUI_WINDOW_MAX; i++) {
        uint64_t x1;
        uint64_t y1;
        uint64_t h;
        if (windows[i].used == 0U) {
            continue;
        }
        h = window_height(&windows[i]);
        if (windows[i].x > (~0ULL - windows[i].w) || windows[i].y > (~0ULL - h)) {
            continue;
        }
        x1 = windows[i].x + windows[i].w;
        y1 = windows[i].y + h;
        if (x < windows[i].x || y < windows[i].y || x >= x1 || y >= y1) {
            continue;
        }
        if (!found || windows[i].z >= best_z) {
            best = i;
            best_z = windows[i].z;
            found = 1U;
        }
    }
    if (!found) {
        return GUI_HIT_NONE;
    }
    if (out_id) {
        *out_id = best;
    }
    {
        uint64_t wx = windows[best].x;
        uint64_t wy = windows[best].y;
        uint64_t ww = windows[best].w;
        uint64_t wh = window_height(&windows[best]);
        uint64_t close_x = ww > GUI_CHROME_PX ? wx + ww - GUI_CHROME_PX : wx;
        uint64_t max_x = ww > (GUI_CHROME_PX * 2ULL) ? wx + ww - (GUI_CHROME_PX * 2ULL) : wx;
        uint64_t min_x = ww > (GUI_CHROME_PX * 3ULL) ? wx + ww - (GUI_CHROME_PX * 3ULL) : wx;
        if (y >= wy + wh - GUI_RESIZE_PX && x >= wx + ww - GUI_RESIZE_PX && windows[best].minimized == 0U) {
            return GUI_HIT_RESIZE;
        }
        if (y < wy + GUI_TITLE_PX) {
            if (x >= close_x) {
                return GUI_HIT_CLOSE;
            }
            if (x >= max_x) {
                return GUI_HIT_MAXIMIZE;
            }
            if (x >= min_x) {
                return GUI_HIT_MINIMIZE;
            }
            return GUI_HIT_TITLE;
        }
        if (windows[best].minimized) {
            return GUI_HIT_TITLE;
        }
        return GUI_HIT_CLIENT;
    }
}

int widget_window_move(uint32_t id, uint64_t x, uint64_t y) {
    struct gui_rect req;
    struct gui_rect hit;
    uint64_t sw;
    uint64_t sh;
    if (id >= GUI_WINDOW_MAX || windows[id].used == 0U) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    (void)surface_damage(windows[id].x, windows[id].y, windows[id].w, window_height(&windows[id]));
    surface_extent(&sw, &sh, 0, 0);
    req.x = x;
    req.y = y;
    req.w = windows[id].w;
    req.h = window_height(&windows[id]);
    hit.x = 0ULL;
    hit.y = 0ULL;
    hit.w = sw;
    hit.h = sh;
    if (!surface_intersect(req, hit, &hit)) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    windows[id].x = hit.x;
    windows[id].y = hit.y;
    windows[id].maximized = 0U;
    (void)surface_damage(hit.x, hit.y, hit.w, hit.h);
    gui_set_status(GUI_STATUS_OK);
    return 0;
}

int widget_window_resize(uint32_t id, uint64_t w, uint64_t h) {
    struct gui_rect req;
    struct gui_rect hit;
    uint64_t sw;
    uint64_t sh;
    if (id >= GUI_WINDOW_MAX || windows[id].used == 0U ||
        w < 16ULL || h < (GUI_TITLE_PX + GUI_STATUS_PX + 8ULL)) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    (void)surface_damage(windows[id].x, windows[id].y, windows[id].w, window_height(&windows[id]));
    surface_extent(&sw, &sh, 0, 0);
    req.x = windows[id].x;
    req.y = windows[id].y;
    req.w = w;
    req.h = h;
    hit.x = 0ULL;
    hit.y = 0ULL;
    hit.w = sw;
    hit.h = sh;
    if (!surface_intersect(req, hit, &hit) || hit.w < 16ULL) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    windows[id].w = hit.w;
    windows[id].h = hit.h;
    windows[id].minimized = 0U;
    windows[id].maximized = 0U;
    (void)surface_damage(hit.x, hit.y, hit.w, hit.h);
    gui_set_status(GUI_STATUS_OK);
    return 0;
}

int widget_window_minimize(uint32_t id) {
    if (id >= GUI_WINDOW_MAX || windows[id].used == 0U) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    (void)surface_damage(windows[id].x, windows[id].y, windows[id].w, window_height(&windows[id]));
    if (windows[id].minimized == 0U) {
        windows[id].rest_x = windows[id].x;
        windows[id].rest_y = windows[id].y;
        windows[id].rest_w = windows[id].w;
        windows[id].rest_h = windows[id].h;
        windows[id].minimized = 1U;
        windows[id].maximized = 0U;
    } else {
        windows[id].x = windows[id].rest_x;
        windows[id].y = windows[id].rest_y;
        windows[id].w = windows[id].rest_w;
        windows[id].h = windows[id].rest_h;
        windows[id].minimized = 0U;
    }
    (void)surface_damage(windows[id].x, windows[id].y, windows[id].w, window_height(&windows[id]));
    gui_set_status(GUI_STATUS_OK);
    return 0;
}

int widget_window_toggle_max(uint32_t id) {
    uint64_t sw;
    uint64_t sh;
    if (id >= GUI_WINDOW_MAX || windows[id].used == 0U) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    (void)surface_damage(windows[id].x, windows[id].y, windows[id].w, window_height(&windows[id]));
    surface_extent(&sw, &sh, 0, 0);
    if (windows[id].maximized == 0U) {
        windows[id].rest_x = windows[id].x;
        windows[id].rest_y = windows[id].y;
        windows[id].rest_w = windows[id].w;
        windows[id].rest_h = windows[id].h;
        windows[id].x = 0ULL;
        windows[id].y = 0ULL;
        windows[id].w = sw;
        windows[id].h = sh;
        windows[id].maximized = 1U;
        windows[id].minimized = 0U;
    } else {
        windows[id].x = windows[id].rest_x;
        windows[id].y = windows[id].rest_y;
        windows[id].w = windows[id].rest_w;
        windows[id].h = windows[id].rest_h;
        windows[id].maximized = 0U;
    }
    (void)surface_damage(windows[id].x, windows[id].y, windows[id].w, window_height(&windows[id]));
    gui_set_status(GUI_STATUS_OK);
    return 0;
}

int widget_window_close(uint32_t id) {
    uint32_t i;
    if (id >= GUI_WINDOW_MAX || windows[id].used == 0U) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    (void)surface_damage(windows[id].x, windows[id].y, windows[id].w, window_height(&windows[id]));
    windows[id].used = 0U;
    windows[id].focused = 0U;
    if (window_count > 0U) {
        window_count = window_count - 1U;
    }
    if (focus_id == id) {
        focus_id = 0U;
        for (i = 0U; i < GUI_WINDOW_MAX; i++) {
            if (windows[i].used) {
                return widget_raise(i);
            }
        }
    }
    gui_set_status(GUI_STATUS_OK);
    return 0;
}

int widget_paint_all(void) {
    uint32_t i;
    for (i = 0U; i < GUI_WINDOW_MAX; i++) {
        if (windows[i].used != 0U && widget_panel_draw(i) != 0) {
            return -1;
        }
    }
    return 0;
}
