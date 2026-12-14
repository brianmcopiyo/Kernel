#include "paint_internal.h"

int32_t ui_min_i32(int32_t a, int32_t b) {
    return a < b ? a : b;
}

int32_t ui_max_i32(int32_t a, int32_t b) {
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

int32_t i32_min_val(int32_t a, int32_t b) {
    return ui_min_i32(a, b);
}

int32_t i32_max_val(int32_t a, int32_t b) {
    return ui_max_i32(a, b);
}

int ui_rect_overlap(ui_rect_t a, ui_rect_t b) {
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

int span_hits(int32_t x, int32_t y, int32_t w, int32_t h, int32_t dx, int32_t dy, int32_t dw, int32_t dh) {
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

int build_front_to_back_order(z_entry_t *out_list, int32_t max_entries) {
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

int pixel_covered_by_painted_fronts(const z_entry_t *order, int32_t front_limit, int32_t px, int32_t py) {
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

int collect_higher_occluders(int32_t win_id, ui_rect_t clip, ui_rect_t *out_occ, int32_t max_occ) {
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
        if (win_id >= 0) {
            if (top->z < self_z) {
                continue;
            }
            if (top->z == self_z && i >= win_id) {
                continue;
            }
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

int occ_list_contains(const ui_rect_t *occ, int32_t occ_n, int32_t px, int32_t py) {
    int32_t i;
    for (i = 0; i < occ_n; i++) {
        if (px >= occ[i].x && px < occ[i].x + occ[i].w && py >= occ[i].y && py < occ[i].y + occ[i].h) {
            return 1;
        }
    }
    return 0;
}

int pixel_occluded_now(int32_t win_id, int32_t px, int32_t py) {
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

void fill_span_front_priority(const z_entry_t *order, int32_t front_limit, int32_t rx, int32_t ry, int32_t rw,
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
