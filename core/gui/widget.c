#include "widget.h"
#include "surface.h"
#include "../textmetric.h"
#include "../smp.h"
#include "../../drivers/gpu/font.h"

extern spinlock_t gpu_lock;

struct gui_window {
    uint32_t used;
    uint32_t focused;
    uint64_t x;
    uint64_t y;
    uint64_t w;
    uint64_t h;
};

static struct gui_window windows[GUI_WINDOW_MAX];
static uint32_t window_count;
static uint32_t focus_id;

static uint64_t snap_axis(uint64_t value, uint64_t step) {
    if (step == 0ULL) {
        return value;
    }
    return (value / step) * step;
}

void widget_reset(void) {
    uint32_t i;
    window_count = 0U;
    focus_id = 0U;
    for (i = 0U; i < GUI_WINDOW_MAX; i++) {
        windows[i].used = 0U;
        windows[i].focused = 0U;
        windows[i].x = 0ULL;
        windows[i].y = 0ULL;
        windows[i].w = 0ULL;
        windows[i].h = 0ULL;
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
            windows[i].x = hit.x;
            windows[i].y = hit.y;
            windows[i].w = hit.w;
            windows[i].h = hit.h;
            window_count = window_count + 1U;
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
    if (id >= GUI_WINDOW_MAX || windows[id].used == 0U) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    if (windows[id].y > (~0ULL - windows[id].h)) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    y1 = windows[id].y + windows[id].h;
    if (surface_fill(windows[id].x, windows[id].y, windows[id].w, windows[id].h, GUI_COLOR_CLIENT) != 0) {
        return -1;
    }
    if (surface_fill(windows[id].x, windows[id].y, windows[id].w, GUI_TITLE_PX, GUI_COLOR_TITLE) != 0) {
        return -1;
    }
    if (surface_fill(windows[id].x, y1 - GUI_STATUS_PX, windows[id].w, GUI_STATUS_PX, GUI_COLOR_STATUS) != 0) {
        return -1;
    }
    if (surface_border(windows[id].x, windows[id].y, windows[id].w, windows[id].h,
                       windows[id].focused ? GUI_COLOR_ACCENT : GUI_COLOR_FRAME) != 0) {
        return -1;
    }
    adv = textmetric_char_adv();
    lead = textmetric_line_leading();
    gx = snap_axis(windows[id].x + 4ULL, adv == 0ULL ? 1ULL : adv);
    gy = snap_axis(windows[id].y + 2ULL, lead == 0ULL ? 1ULL : lead);
    if (surface_in_bounds(gx, gy)) {
        spinlock_acquire(&gpu_lock);
        font_draw_glyph(gx, gy, 'W', GUI_COLOR_TEXT, GUI_COLOR_TITLE);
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
    if (id >= GUI_WINDOW_MAX || windows[id].used == 0U || percent > 100U) {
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
    if (surface_fill(bar_x, bar_y, bar_w, bar_h, GUI_COLOR_FRAME) != 0) {
        return -1;
    }
    if (fill_w > 0ULL && surface_fill(bar_x, bar_y, fill_w, bar_h, GUI_COLOR_METER) != 0) {
        return -1;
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
