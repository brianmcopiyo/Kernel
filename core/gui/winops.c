#include "widget_internal.h"
#include "desktop_internal.h"
#include "paint.h"
#include "surface.h"
#include "../../libgui/form.h"

void sync_terminal_viewport_preserve_text(void);

void mark_window_with_border_dirty(const struct gui_window *w) {
    int32_t pad;
    int32_t x0;
    int32_t y0;
    int32_t ww;
    int32_t wh;
    if (!w) {
        return;
    }
    pad = 2;
    x0 = (int32_t)w->x - pad;
    y0 = (int32_t)w->y - pad;
    ww = (int32_t)w->w + pad * 2;
    wh = window_current_height(w) + pad * 2;
    surface_mark_dirty(x0, y0, ww, wh);
}

void mark_overlapping_windows_dirty(int32_t target_id) {
    struct gui_window *target = window_slot_active(target_id);
    ui_rect_t tr_rect;
    int32_t i;
    if (!target || target->minimized) {
        return;
    }
    tr_rect.x = (int32_t)target->x;
    tr_rect.y = (int32_t)target->y;
    tr_rect.w = (int32_t)target->w;
    tr_rect.h = window_current_height(target);
    for (i = 0; i < (int32_t)GUI_WINDOW_MAX; i++) {
        struct gui_window *other;
        ui_rect_t or_rect;
        if (i == target_id) {
            continue;
        }
        other = window_slot_active(i);
        if (!other || other->minimized) {
            continue;
        }
        or_rect.x = (int32_t)other->x;
        or_rect.y = (int32_t)other->y;
        or_rect.w = (int32_t)other->w;
        or_rect.h = window_current_height(other);
        if (ui_rect_overlap(or_rect, tr_rect)) {
            mark_window_with_border_dirty(other);
        }
    }
}

void mark_overlapping_intersection_dirty(int32_t target_id) {
    struct gui_window *target = window_slot_active(target_id);
    ui_rect_t tr_rect;
    int32_t i;
    int32_t pad = 2;
    if (!target || target->minimized) {
        return;
    }
    tr_rect.x = (int32_t)target->x;
    tr_rect.y = (int32_t)target->y;
    tr_rect.w = (int32_t)target->w;
    tr_rect.h = window_current_height(target);
    for (i = 0; i < (int32_t)GUI_WINDOW_MAX; i++) {
        struct gui_window *other;
        ui_rect_t or_rect;
        int32_t x0;
        int32_t y0;
        int32_t x1;
        int32_t y1;
        if (i == target_id) {
            continue;
        }
        other = window_slot_active(i);
        if (!other || other->minimized) {
            continue;
        }
        if (other->z < target->z || (other->z == target->z && i >= target_id)) {
            continue;
        }
        or_rect.x = (int32_t)other->x;
        or_rect.y = (int32_t)other->y;
        or_rect.w = (int32_t)other->w;
        or_rect.h = window_current_height(other);
        if (!ui_rect_overlap(or_rect, tr_rect)) {
            continue;
        }
        x0 = or_rect.x > tr_rect.x ? or_rect.x : tr_rect.x;
        y0 = or_rect.y > tr_rect.y ? or_rect.y : tr_rect.y;
        x1 = (or_rect.x + or_rect.w) < (tr_rect.x + tr_rect.w) ? (or_rect.x + or_rect.w) : (tr_rect.x + tr_rect.w);
        y1 = (or_rect.y + or_rect.h) < (tr_rect.y + tr_rect.h) ? (or_rect.y + or_rect.h) : (tr_rect.y + tr_rect.h);
        surface_mark_dirty(x0 - pad, y0 - pad, (x1 - x0) + pad * 2, (y1 - y0) + pad * 2);
    }
}

static void normalize_z_order_if_needed(void) {
    uint32_t max_z = 0U;
    int32_t i;
    int32_t pass;
    for (i = 0; i < (int32_t)GUI_WINDOW_MAX; i++) {
        struct gui_window *w = window_slot_active(i);
        if (w && w->z > max_z) {
            max_z = w->z;
        }
    }
    if (max_z < 0x7FFFFFF0U) {
        return;
    }
    for (pass = 0; pass < (int32_t)GUI_WINDOW_MAX; pass++) {
        int32_t min_idx = -1;
        uint32_t min_z = 0xFFFFFFFFU;
        struct gui_window *mw;
        for (i = 0; i < (int32_t)GUI_WINDOW_MAX; i++) {
            struct gui_window *w = window_slot_active(i);
            if (w && w->z < min_z) {
                min_z = w->z;
                min_idx = i;
            }
        }
        if (min_idx < 0) {
            break;
        }
        mw = window_slot_active(min_idx);
        if (mw) {
            mw->z = (uint32_t)(pass + 1) * 10U;
        }
    }
    z_top = (uint32_t)GUI_WINDOW_MAX * 10U;
}

static int32_t restore_clamp_bound(int32_t v, int32_t lo, int32_t hi) {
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

void window_focus_and_raise_clean(int32_t target_id) {
    struct gui_window *target = window_slot_active(target_id);
    uint32_t top_z = 0U;
    int32_t i;
    if (!target) {
        return;
    }
    normalize_z_order_if_needed();
    for (i = 0; i < (int32_t)GUI_WINDOW_MAX; i++) {
        struct gui_window *w = window_slot_active(i);
        if (w) {
            w->focused = (i == target_id) ? 1U : 0U;
            if (w->z > top_z) {
                top_z = w->z;
            }
        }
    }
    if (top_z < 0xFFFFFFF0U) {
        target->z = top_z + 1U;
    } else {
        normalize_z_order_if_needed();
        target->z = (uint32_t)GUI_WINDOW_MAX * 10U + 1U;
    }
    z_top = target->z;
    target->focused = 1U;
    target->minimized = 0U;
    focus_id = (uint32_t)target_id;
    input_commit_or_abort_on_slot_change(target_id);
    mark_window_with_border_dirty(target);
    mark_overlapping_windows_dirty(target_id);
    desktop_mark_dock_dirty();
}

int32_t pick_next_focusable_window(int32_t exclude_id) {
    int32_t best_id = -1;
    uint32_t best_z = 0U;
    int32_t i;
    for (i = 0; i < (int32_t)GUI_WINDOW_MAX; i++) {
        struct gui_window *w;
        if (i == exclude_id) {
            continue;
        }
        w = window_slot_active(i);
        if (!w || w->minimized) {
            continue;
        }
        if (best_id < 0 || w->z > best_z) {
            best_id = i;
            best_z = w->z;
        }
    }
    if (best_id >= 0) {
        return best_id;
    }
    for (i = 0; i < (int32_t)GUI_WINDOW_MAX; i++) {
        struct gui_window *w;
        if (i == exclude_id) {
            continue;
        }
        w = window_slot_active(i);
        if (w) {
            return i;
        }
    }
    return -1;
}

void window_close_slot(int32_t win_id) {
    if (win_id < 0 || (uint32_t)win_id >= GUI_WINDOW_MAX || windows[win_id].used == 0U) {
        return;
    }
    windows[win_id].used = 0U;
    windows[win_id].focused = 0U;
    windows[win_id].minimized = 0U;
    windows[win_id].maximized = 0U;
    windows[win_id].z = 0U;
    windows[win_id].x = 0ULL;
    windows[win_id].y = 0ULL;
    windows[win_id].w = 0ULL;
    windows[win_id].h = 0ULL;
    windows[win_id].rest_x = 0ULL;
    windows[win_id].rest_y = 0ULL;
    windows[win_id].rest_w = 0ULL;
    windows[win_id].rest_h = 0ULL;
    if (window_count > 0U) {
        window_count = window_count - 1U;
    }
    if (focus_id == (uint32_t)win_id) {
        focus_id = 0U;
    }
}

void close_window_and_refocus(int32_t win_id) {
    struct gui_window *w = window_slot_active(win_id);
    int32_t wx;
    int32_t wy;
    int32_t ww;
    int32_t wh;
    int32_t was_focused;
    int32_t next_id;
    if (!w) {
        return;
    }
    wx = (int32_t)w->x;
    wy = (int32_t)w->y;
    ww = (int32_t)w->w;
    wh = window_current_height(w);
    was_focused = w->focused ? 1 : 0;
    input_commit_or_abort_on_slot_change(win_id);
    window_close_slot(win_id);
    surface_mark_dirty(wx - 2, wy - 2, ww + 4, wh + 4);
    desktop_mark_dock_dirty();
    if (was_focused) {
        next_id = pick_next_focusable_window(win_id);
        if (next_id >= 0) {
            window_focus_and_raise_clean(next_id);
        }
    }
}

static void window_restore_clamped(struct gui_window *w, int32_t scr_w, int32_t scr_h, int32_t bar_h, int32_t dock_h) {
    int32_t rw;
    int32_t rh;
    int32_t max_w;
    int32_t max_h;
    int32_t rx;
    int32_t ry;
    if (!w) {
        return;
    }
    rw = (int32_t)w->rest_w > 120 ? (int32_t)w->rest_w : 320;
    rh = (int32_t)w->rest_h > 80 ? (int32_t)w->rest_h : 200;
    max_w = scr_w - 8 > 120 ? scr_w - 8 : 120;
    max_h = scr_h - bar_h - dock_h - 12 > 80 ? scr_h - bar_h - dock_h - 12 : 80;
    if (rw > max_w) {
        rw = max_w;
    }
    if (rh > max_h) {
        rh = max_h;
    }
    rx = restore_clamp_bound((int32_t)w->rest_x, 0, scr_w - rw > 0 ? scr_w - rw : 0);
    ry = restore_clamp_bound((int32_t)w->rest_y, bar_h, scr_h - dock_h - rh > bar_h ? scr_h - dock_h - rh : bar_h);
    w->x = (uint64_t)rx;
    w->y = (uint64_t)ry;
    w->w = (uint64_t)rw;
    w->h = (uint64_t)rh;
    w->maximized = 0U;
    w->minimized = 0U;
}

int widget_raise(uint32_t id) {
    if (id >= GUI_WINDOW_MAX || windows[id].used == 0U) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    window_focus_and_raise_clean((int32_t)id);
    gui_set_status(GUI_STATUS_OK);
    return 0;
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
    int32_t current_id = -1;
    uint32_t top_z = 0U;
    int32_t step;
    int32_t i;
    if (window_count == 0U) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    for (i = 0; i < (int32_t)GUI_WINDOW_MAX; i++) {
        struct gui_window *w = window_slot_active(i);
        if (w && !w->minimized && (current_id < 0 || w->z > top_z)) {
            current_id = i;
            top_z = w->z;
        }
    }
    if (current_id < 0) {
        current_id = (int32_t)focus_id;
    }
    for (step = 1; step <= (int32_t)GUI_WINDOW_MAX; step++) {
        int32_t cand = (current_id < 0 ? 0 : current_id + step) % (int32_t)GUI_WINDOW_MAX;
        struct gui_window *w = window_slot_active(cand);
        if (!w) {
            continue;
        }
        if (w->minimized) {
            (void)widget_window_minimize((uint32_t)cand);
        }
        return widget_raise((uint32_t)cand);
    }
    gui_set_status(GUI_STATUS_RANGE);
    return -1;
}

static int32_t drag_clamp(int32_t v, int32_t lo, int32_t hi) {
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

struct gui_window *window_slot_active(int32_t id) {
    if (id < 0 || (uint32_t)id >= GUI_WINDOW_MAX || windows[id].used == 0U) {
        return 0;
    }
    return &windows[id];
}

int32_t window_current_height(const struct gui_window *win) {
    return (int32_t)window_height(win);
}

static int32_t form_hit_region(const struct gui_window *win, int32_t px, int32_t py) {
    libgui_form_t form;
    uint32_t id;
    if (!win) {
        return LIBGUI_FORM_HIT_NONE;
    }
    id = (uint32_t)(win - windows);
    if (widget_fill_form(id, &form) != 0) {
        return LIBGUI_FORM_HIT_NONE;
    }
    return libgui_form_hit(&form, px, py);
}

int32_t topmost_window_hit_test(int32_t px, int32_t py, int32_t *out_region) {
    int32_t best_id = -1;
    uint32_t best_z = 0U;
    int32_t best_region = 0;
    int32_t i;
    for (i = 0; i < (int32_t)GUI_WINDOW_MAX; i++) {
        struct gui_window *w = window_slot_active(i);
        int32_t reg;
        if (!w) {
            continue;
        }
        reg = form_hit_region(w, px, py);
        if (reg != 0 && (best_id < 0 || w->z > best_z)) {
            best_id = i;
            best_z = w->z;
            best_region = reg;
        }
    }
    if (out_region) {
        *out_region = best_region;
    }
    return best_id;
}

void emit_drag_delta_damage(int32_t old_x, int32_t old_y, int32_t new_x, int32_t new_y, int32_t w, int32_t h) {
    (void)damage_add_rect((uint64_t)old_x, (uint64_t)old_y, (uint64_t)w, (uint64_t)h);
    (void)damage_add_rect((uint64_t)new_x, (uint64_t)new_y, (uint64_t)w, (uint64_t)h);
}

void drag_move_window_clean(int32_t win_id, int32_t target_x, int32_t target_y, int32_t min_y, int32_t max_w,
                            int32_t max_h) {
    struct gui_window *w = window_slot_active(win_id);
    int32_t wh;
    int32_t max_x;
    int32_t max_y;
    int32_t nx;
    int32_t ny;
    int32_t ox;
    int32_t oy;
    if (!w) {
        return;
    }
    wh = window_current_height(w);
    max_x = max_w - (int32_t)w->w > 0 ? max_w - (int32_t)w->w : 0;
    max_y = max_h - wh > min_y ? max_h - wh : min_y;
    nx = drag_clamp(target_x, 0, max_x);
    ny = drag_clamp(target_y, min_y, max_y);
    if (nx == (int32_t)w->x && ny == (int32_t)w->y) {
        return;
    }
    ox = (int32_t)w->x;
    oy = (int32_t)w->y;
    surface_mark_dirty(ox - 2, oy - 2, (int32_t)w->w + 4, wh + 4);
    mark_overlapping_windows_dirty(win_id);
    w->x = (uint64_t)nx;
    w->y = (uint64_t)ny;
    w->maximized = 0U;
    mark_window_with_border_dirty(w);
    mark_overlapping_windows_dirty(win_id);
    if ((uint32_t)win_id == term_id) {
        sync_terminal_viewport_preserve_text();
    }
}

void window_drag_step_locked(int32_t win_id, int32_t new_x, int32_t new_y, int32_t min_y, int32_t max_w, int32_t max_h) {
    drag_move_window_clean(win_id, new_x, new_y, min_y, max_w, max_h);
}

static uint32_t map_form_hit(int32_t hit) {
    if (hit == LIBGUI_FORM_HIT_CLOSE) {
        return GUI_HIT_CLOSE;
    }
    if (hit == LIBGUI_FORM_HIT_MAX) {
        return GUI_HIT_MAXIMIZE;
    }
    if (hit == LIBGUI_FORM_HIT_MIN) {
        return GUI_HIT_MINIMIZE;
    }
    if (hit == LIBGUI_FORM_HIT_RESIZE) {
        return GUI_HIT_RESIZE;
    }
    if (hit == LIBGUI_FORM_HIT_TITLE) {
        return GUI_HIT_TITLE;
    }
    if (hit == LIBGUI_FORM_HIT_CLIENT) {
        return GUI_HIT_CLIENT;
    }
    return GUI_HIT_NONE;
}

uint32_t widget_hit_test(uint64_t x, uint64_t y, uint32_t *out_id) {
    int32_t region = 0;
    int32_t id = topmost_window_hit_test((int32_t)x, (int32_t)y, &region);
    if (out_id) {
        *out_id = id < 0 ? GUI_WINDOW_MAX : (uint32_t)id;
    }
    if (id < 0) {
        return GUI_HIT_NONE;
    }
    return map_form_hit(region);
}

int widget_window_move(uint32_t id, uint64_t x, uint64_t y) {
    uint64_t sw;
    uint64_t sh;
    if (id >= GUI_WINDOW_MAX || windows[id].used == 0U) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    surface_extent(&sw, &sh, 0, 0);
    window_drag_step_locked((int32_t)id, (int32_t)x, (int32_t)y, 0, (int32_t)sw, (int32_t)sh);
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
    mark_window_with_border_dirty(&windows[id]);
    mark_overlapping_windows_dirty((int32_t)id);
    if (id == term_id) {
        sync_terminal_viewport_preserve_text();
    }
    gui_set_status(GUI_STATUS_OK);
    return 0;
}

int widget_window_minimize(uint32_t id) {
    struct gui_window *w;
    int32_t prev_h;
    int32_t next_h;
    int32_t max_h;
    int32_t wx;
    int32_t wy;
    int32_t ww;
    if (id >= GUI_WINDOW_MAX || windows[id].used == 0U) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    w = &windows[id];
    prev_h = window_current_height(w);
    wx = (int32_t)w->x;
    wy = (int32_t)w->y;
    ww = (int32_t)w->w;
    if (w->minimized == 0U) {
        int32_t was_focused = w->focused ? 1 : 0;
        input_commit_or_abort_on_slot_change((int32_t)id);
        mark_overlapping_windows_dirty((int32_t)id);
        w->rest_x = w->x;
        w->rest_y = w->y;
        w->rest_w = w->w;
        w->rest_h = w->h;
        w->minimized = 1U;
        w->maximized = 0U;
        w->focused = 0U;
        if (was_focused) {
            int32_t next_id = pick_next_focusable_window((int32_t)id);
            if (next_id >= 0) {
                window_focus_and_raise_clean(next_id);
            } else if (focus_id == id) {
                focus_id = 0U;
            }
        }
    } else {
        w->minimized = 0U;
        window_focus_and_raise_clean((int32_t)id);
        mark_overlapping_windows_dirty((int32_t)id);
    }
    next_h = window_current_height(w);
    max_h = prev_h > next_h ? prev_h : next_h;
    surface_mark_dirty(wx - 2, wy - 2, ww + 4, max_h + 4);
    desktop_mark_dock_dirty();
    if (w->minimized == 0U && id == term_id) {
        sync_terminal_viewport_preserve_text();
    }
    gui_set_status(GUI_STATUS_OK);
    return 0;
}

int widget_window_toggle_max(uint32_t id) {
    struct gui_window *w;
    uint64_t sw;
    uint64_t sh;
    int32_t bar_h = (int32_t)DESKTOP_BAR_H;
    int32_t dock_h = (int32_t)DESKTOP_DOCK_H;
    int32_t avail_h;
    int32_t nw;
    if (id >= GUI_WINDOW_MAX || windows[id].used == 0U) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    w = &windows[id];
    mark_window_with_border_dirty(w);
    mark_overlapping_windows_dirty((int32_t)id);
    surface_extent(&sw, &sh, 0, 0);
    if (w->maximized == 0U) {
        w->rest_x = w->x;
        w->rest_y = w->y;
        w->rest_w = w->w;
        w->rest_h = w->h;
        w->x = 8ULL;
        w->y = (uint64_t)bar_h + 4ULL;
        nw = (int32_t)sw - 16;
        w->w = nw > 160 ? (uint64_t)nw : w->w;
        avail_h = (int32_t)sh - (bar_h + 4) - (dock_h + 12);
        w->h = avail_h > 120 ? (uint64_t)avail_h : w->h;
        w->minimized = 0U;
        w->maximized = 1U;
    } else {
        window_restore_clamped(w, (int32_t)sw, (int32_t)sh, bar_h, dock_h);
    }
    window_focus_and_raise_clean((int32_t)id);
    mark_window_with_border_dirty(w);
    mark_overlapping_windows_dirty((int32_t)id);
    if (id == term_id) {
        sync_terminal_viewport_preserve_text();
    }
    gui_set_status(GUI_STATUS_OK);
    return 0;
}

int widget_window_close(uint32_t id) {
    if (id >= GUI_WINDOW_MAX || windows[id].used == 0U) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    close_window_and_refocus((int32_t)id);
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
