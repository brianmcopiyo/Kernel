#include "widget_internal.h"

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
