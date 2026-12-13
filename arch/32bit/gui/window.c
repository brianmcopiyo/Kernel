#include "internal.h"

const struct gui32_palette *ui32_palette(void) {
    return &palette;
}

uint32_t ui32_window_count(void) {
    return window_count;
}

uint32_t ui32_focus(void) {
    return focus_id;
}

int ui32_window_open(uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
    uint32_t i;
    struct gui32_rect req;
    struct gui32_rect hit;
    if (!priv_ok()) {
        return -1;
    }
    req.x = x;
    req.y = y;
    req.w = w;
    req.h = h;
    if (!intersect_rect(req, surface_rect(), &hit) || hit.w < 8U || hit.h < (GUI32_TITLE_PX + GUI32_STATUS_PX + 4U)) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    for (i = 0U; i < GUI32_WINDOW_MAX; i++) {
        if (windows[i].used == 0U) {
            windows[i].used = 1U;
            windows[i].minimized = 0U;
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
            (void)damage_rect(hit.x, hit.y, hit.w, hit.h);
            return ui32_window_focus(i);
        }
    }
    last_status = GUI32_STATUS_FULL;
    return -1;
}

int ui32_window_focus(uint32_t id) {
    uint32_t i;
    if (!priv_ok()) {
        return -1;
    }
    if (id >= GUI32_WINDOW_MAX || windows[id].used == 0U) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    for (i = 0U; i < GUI32_WINDOW_MAX; i++) {
        windows[i].focused = 0U;
    }
    windows[id].focused = 1U;
    focus_id = id;
    last_status = GUI32_STATUS_OK;
    return 0;
}

int ui32_panel_draw(uint32_t id) {
    uint32_t h;
    if (!priv_ok()) {
        return -1;
    }
    if (id >= GUI32_WINDOW_MAX || windows[id].used == 0U) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    h = window_height(&windows[id]);
    if (windows[id].minimized) {
        if (gui32_fill(windows[id].x, windows[id].y, windows[id].w, h, palette.title) != 0) {
            return -1;
        }
        return gui32_border(windows[id].x, windows[id].y, windows[id].w, h, palette.accent);
    }
    return gui32_frame(windows[id].x, windows[id].y, windows[id].w, windows[id].h);
}

int ui32_meter(uint32_t id, uint32_t percent) {
    uint32_t bar_x;
    uint32_t bar_y;
    uint32_t bar_w;
    uint32_t bar_h;
    uint32_t fill_w;
    uint32_t prod;
    if (!priv_ok()) {
        return -1;
    }
    if (id >= GUI32_WINDOW_MAX || windows[id].used == 0U || percent > 100U) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    bar_x = windows[id].x + 4U;
    bar_y = windows[id].y + windows[id].h - GUI32_STATUS_PX + 4U;
    bar_w = windows[id].w > 8U ? windows[id].w - 8U : 1U;
    bar_h = 4U;
    if (!variant_mul32_ok(bar_w, percent, &prod)) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    fill_w = prod / 100U;
    if (fill_w == 0U && percent > 0U) {
        fill_w = 1U;
    }
    if (fill_w > bar_w) {
        fill_w = bar_w;
    }
    if (gui32_fill(bar_x, bar_y, bar_w, bar_h, palette.frame) != 0) {
        return -1;
    }
    if (fill_w > 0U && gui32_fill(bar_x, bar_y, fill_w, bar_h, palette.meter) != 0) {
        return -1;
    }
    last_status = GUI32_STATUS_OK;
    return 0;
}

int ui32_raise(uint32_t id) {
    if (!priv_ok()) {
        return -1;
    }
    if (id >= GUI32_WINDOW_MAX || windows[id].used == 0U) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    if (z_top < 0xFFFFFFFFU) {
        z_top = z_top + 1U;
    }
    windows[id].z = z_top;
    (void)damage_rect(windows[id].x, windows[id].y, windows[id].w, window_height(&windows[id]));
    return ui32_window_focus(id);
}

int ui32_cycle_focus(void) {
    uint32_t start;
    uint32_t i;
    uint32_t n;
    if (!priv_ok()) {
        return -1;
    }
    if (window_count == 0U) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    start = focus_id + 1U;
    for (n = 0U; n < GUI32_WINDOW_MAX; n++) {
        i = (start + n) % GUI32_WINDOW_MAX;
        if (windows[i].used) {
            return ui32_raise(i);
        }
    }
    last_status = GUI32_STATUS_RANGE;
    return -1;
}

uint32_t ui32_hit_test(uint32_t x, uint32_t y, uint32_t *out_id) {
    uint32_t best = GUI32_WINDOW_MAX;
    uint32_t best_z = 0U;
    uint32_t i;
    uint32_t found = 0U;
    if (out_id) {
        *out_id = GUI32_WINDOW_MAX;
    }
    for (i = 0U; i < GUI32_WINDOW_MAX; i++) {
        uint32_t x1;
        uint32_t y1;
        uint32_t h;
        if (windows[i].used == 0U) {
            continue;
        }
        h = window_height(&windows[i]);
        if (!rect_end(windows[i].x, windows[i].w, &x1) || !rect_end(windows[i].y, h, &y1)) {
            continue;
        }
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
        return UI32_HIT_NONE;
    }
    if (out_id) {
        *out_id = best;
    }
    {
        uint32_t wx = windows[best].x;
        uint32_t wy = windows[best].y;
        uint32_t ww = windows[best].w;
        uint32_t close_x;
        uint32_t max_x;
        uint32_t min_x;
        uint32_t y1 = wy + window_height(&windows[best]);
        if (ww > 18U) {
            close_x = wx + ww - 18U;
        } else {
            close_x = wx;
        }
        if (ww > 32U) {
            max_x = wx + ww - 32U;
        } else {
            max_x = wx;
        }
        if (ww > 46U) {
            min_x = wx + ww - 46U;
        } else {
            min_x = wx;
        }
        if (windows[best].minimized == 0U && y >= y1 - 8U && x >= wx + ww - 8U) {
            return UI32_HIT_RESIZE;
        }
        if (y < wy + GUI32_TITLE_PX) {
            if (x >= close_x) {
                return UI32_HIT_CLOSE;
            }
            if (x >= max_x) {
                return UI32_HIT_MAXIMIZE;
            }
            if (x >= min_x) {
                return UI32_HIT_MINIMIZE;
            }
            return UI32_HIT_TITLE;
        }
        if (windows[best].minimized) {
            return UI32_HIT_TITLE;
        }
        return UI32_HIT_CLIENT;
    }
}

int ui32_window_move(uint32_t id, uint32_t x, uint32_t y) {
    struct gui32_rect req;
    struct gui32_rect hit;
    if (!priv_ok()) {
        return -1;
    }
    if (id >= GUI32_WINDOW_MAX || windows[id].used == 0U) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    (void)damage_rect(windows[id].x, windows[id].y, windows[id].w, window_height(&windows[id]));
    req.x = x;
    req.y = y;
    req.w = windows[id].w;
    req.h = window_height(&windows[id]);
    if (!intersect_rect(req, surface_rect(), &hit)) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    windows[id].x = hit.x;
    windows[id].y = hit.y;
    (void)damage_rect(hit.x, hit.y, hit.w, hit.h);
    last_status = GUI32_STATUS_OK;
    return 0;
}

int ui32_window_resize(uint32_t id, uint32_t w, uint32_t h) {
    struct gui32_rect req;
    struct gui32_rect hit;
    if (!priv_ok()) {
        return -1;
    }
    if (id >= GUI32_WINDOW_MAX || windows[id].used == 0U ||
        w < 8U || h < (GUI32_TITLE_PX + GUI32_STATUS_PX + 4U)) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    (void)damage_rect(windows[id].x, windows[id].y, windows[id].w, window_height(&windows[id]));
    req.x = windows[id].x;
    req.y = windows[id].y;
    req.w = w;
    req.h = h;
    if (!intersect_rect(req, surface_rect(), &hit) || hit.w < 8U ||
        hit.h < (GUI32_TITLE_PX + GUI32_STATUS_PX + 4U)) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    windows[id].w = hit.w;
    windows[id].h = hit.h;
    windows[id].minimized = 0U;
    (void)damage_rect(hit.x, hit.y, hit.w, hit.h);
    last_status = GUI32_STATUS_OK;
    return 0;
}

int ui32_window_minimize(uint32_t id) {
    if (!priv_ok()) {
        return -1;
    }
    if (id >= GUI32_WINDOW_MAX || windows[id].used == 0U) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    (void)damage_rect(windows[id].x, windows[id].y, windows[id].w, window_height(&windows[id]));
    if (windows[id].minimized == 0U) {
        windows[id].rest_x = windows[id].x;
        windows[id].rest_y = windows[id].y;
        windows[id].rest_w = windows[id].w;
        windows[id].rest_h = windows[id].h;
        windows[id].minimized = 1U;
    } else {
        windows[id].x = windows[id].rest_x;
        windows[id].y = windows[id].rest_y;
        windows[id].w = windows[id].rest_w;
        windows[id].h = windows[id].rest_h;
        windows[id].minimized = 0U;
    }
    (void)damage_rect(windows[id].x, windows[id].y, windows[id].w, window_height(&windows[id]));
    last_status = GUI32_STATUS_OK;
    return 0;
}

int ui32_window_close(uint32_t id) {
    if (!priv_ok()) {
        return -1;
    }
    if (id >= GUI32_WINDOW_MAX || windows[id].used == 0U) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    (void)damage_rect(windows[id].x, windows[id].y, windows[id].w, window_height(&windows[id]));
    windows[id].used = 0U;
    windows[id].focused = 0U;
    if (window_count > 0U) {
        window_count = window_count - 1U;
    }
    if (focus_id == id) {
        uint32_t i;
        focus_id = 0U;
        for (i = 0U; i < GUI32_WINDOW_MAX; i++) {
            if (windows[i].used) {
                return ui32_raise(i);
            }
        }
    }
    last_status = GUI32_STATUS_OK;
    return 0;
}
