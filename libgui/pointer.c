#include "pointer.h"
#include "bridge.h"
#include "rect.h"
#include "../core/gui.h"
#include "../core/gui/cursor.h"
#include "../drivers/input/ps2_mouse.h"

typedef struct {
    int32_t x;
    int32_t y;
    uint32_t buttons;
    int32_t dirty;
} pointer_owner_t;

static pointer_owner_t g_ptr_owner;
static uint64_t bound_w;
static uint64_t bound_h;
static int32_t last_draw_x;
static int32_t last_draw_y;
static int have_last_draw;
static int needs_redraw;
static libgui_pointer_release_fn g_release_hook;
static libgui_pointer_dirty_fn g_dirty_hook;
static libgui_pointer_present_fn g_present_hook;

void libgui_pointer_set_release_hook(libgui_pointer_release_fn fn) {
    g_release_hook = fn;
}

void libgui_pointer_set_dirty_hook(libgui_pointer_dirty_fn fn) {
    g_dirty_hook = fn;
}

void libgui_pointer_set_present_hook(libgui_pointer_present_fn fn) {
    g_present_hook = fn;
}

void pointer_owner_mark_cursor_region(int32_t old_x, int32_t old_y, int32_t new_x, int32_t new_y) {
    if (g_dirty_hook != 0) {
        g_dirty_hook(old_x, old_y, new_x, new_y);
    }
}

void pointer_owner_set_pos(int32_t nx, int32_t ny, int32_t fb_w, int32_t fb_h) {
    int32_t ox = g_ptr_owner.x;
    int32_t oy = g_ptr_owner.y;
    int32_t cx = libgui_i32_clamp(nx, 0, fb_w > 0 ? fb_w - 1 : 0);
    int32_t cy = libgui_i32_clamp(ny, 0, fb_h > 0 ? fb_h - 1 : 0);
    if (cx != ox || cy != oy) {
        g_ptr_owner.x = cx;
        g_ptr_owner.y = cy;
        g_ptr_owner.dirty = 1;
        needs_redraw = 1;
        ps2_mouse_set_coords(cx, cy);
        pointer_owner_mark_cursor_region(ox, oy, cx, cy);
    }
}

void pointer_owner_apply_delta(int32_t dx, int32_t dy, int32_t fb_w, int32_t fb_h) {
    pointer_owner_set_pos(g_ptr_owner.x + dx, g_ptr_owner.y + dy, fb_w, fb_h);
}

void pointer_owner_update_buttons(uint32_t next_buttons, int32_t px, int32_t py) {
    uint32_t prev = g_ptr_owner.buttons;
    uint32_t left_down;
    uint32_t prev_left;
    g_ptr_owner.buttons = next_buttons;
    left_down = (next_buttons & 1U) != 0U ? 1U : 0U;
    prev_left = (prev & 1U) != 0U ? 1U : 0U;
    if (!left_down && prev_left && g_release_hook != 0) {
        g_release_hook(px, py);
    }
}

void libgui_pointer_reset(void) {
    g_ptr_owner.x = 0;
    g_ptr_owner.y = 0;
    g_ptr_owner.buttons = 0U;
    g_ptr_owner.dirty = 1;
    bound_w = 0ULL;
    bound_h = 0ULL;
    have_last_draw = 0;
    needs_redraw = 1;
}

void libgui_pointer_bounds(uint64_t width, uint64_t height) {
    bound_w = width;
    bound_h = height;
    {
        int32_t max_x = bound_w > 1ULL ? (int32_t)(bound_w - 1ULL) : 0;
        int32_t max_y = bound_h > 1ULL ? (int32_t)(bound_h - 1ULL) : 0;
        g_ptr_owner.x = libgui_i32_clamp(g_ptr_owner.x, 0, max_x);
        g_ptr_owner.y = libgui_i32_clamp(g_ptr_owner.y, 0, max_y);
    }
}

void libgui_pointer_warp(int32_t x, int32_t y) {
    int32_t fw = bound_w > 0ULL ? (int32_t)bound_w : 0;
    int32_t fh = bound_h > 0ULL ? (int32_t)bound_h : 0;
    if (fw == 0 || fh == 0) {
        uint64_t sw = 0;
        uint64_t sh = 0;
        if (libgui_surface_size(&sw, &sh) == 0) {
            fw = (int32_t)sw;
            fh = (int32_t)sh;
            bound_w = sw;
            bound_h = sh;
        }
    }
    pointer_owner_set_pos(x, y, fw, fh);
}

int libgui_pointer_apply_delta(int32_t dx, int32_t dy) {
    int32_t fw = bound_w > 0ULL ? (int32_t)bound_w : 0;
    int32_t fh = bound_h > 0ULL ? (int32_t)bound_h : 0;
    if (fw == 0 || fh == 0) {
        uint64_t sw = 0;
        uint64_t sh = 0;
        if (libgui_surface_size(&sw, &sh) == 0) {
            fw = (int32_t)sw;
            fh = (int32_t)sh;
            bound_w = sw;
            bound_h = sh;
        }
    }
    pointer_owner_apply_delta(dx, dy, fw, fh);
    return 0;
}

void libgui_pointer_move_delta(int32_t dx, int32_t dy) {
    (void)libgui_pointer_apply_delta(dx, dy);
}

void libgui_pointer_nudge(int32_t dx, int32_t dy) {
    (void)libgui_pointer_apply_delta(dx, dy);
    libgui_pointer_invalidate();
    libgui_pointer_draw();
}

void libgui_pointer_buttons(uint8_t buttons) {
    pointer_owner_update_buttons((uint32_t)buttons, g_ptr_owner.x, g_ptr_owner.y);
}

void libgui_pointer_set_buttons(uint8_t buttons) {
    pointer_owner_update_buttons((uint32_t)buttons, g_ptr_owner.x, g_ptr_owner.y);
}

int32_t libgui_pointer_x(void) {
    return g_ptr_owner.x;
}

int32_t libgui_pointer_y(void) {
    return g_ptr_owner.y;
}

uint8_t libgui_pointer_buttons_get(void) {
    return (uint8_t)(g_ptr_owner.buttons & 0xFFU);
}

void libgui_pointer_invalidate(void) {
    have_last_draw = 0;
    needs_redraw = 1;
    g_ptr_owner.dirty = 1;
}

int libgui_pointer_needs_redraw(void) {
    return needs_redraw || g_ptr_owner.dirty || !have_last_draw;
}

void libgui_pointer_sync_ps2(void) {
    if (ps2_mouse_x() != g_ptr_owner.x || ps2_mouse_y() != g_ptr_owner.y) {
        pointer_owner_set_pos(ps2_mouse_x(), ps2_mouse_y(), bound_w > 0ULL ? (int32_t)bound_w : 0,
                              bound_h > 0ULL ? (int32_t)bound_h : 0);
    }
    pointer_owner_update_buttons((uint32_t)ps2_mouse_buttons(), g_ptr_owner.x, g_ptr_owner.y);
}

void libgui_pointer_draw(void) {
    uint64_t sw = 0;
    uint64_t sh = 0;
    const struct gui_palette *pal;
    if (have_last_draw && last_draw_x == g_ptr_owner.x && last_draw_y == g_ptr_owner.y && pointer_overlay_saved() &&
        !needs_redraw && !g_ptr_owner.dirty) {
        return;
    }
    if (libgui_surface_size(&sw, &sh) != 0 || sw == 0ULL || sh == 0ULL) {
        return;
    }
    pal = gui_palette();
    pointer_overlay_hide_before_paint((int32_t)sw, (int32_t)sh);
    pointer_overlay_show_after_paint(g_ptr_owner.x, g_ptr_owner.y, (int32_t)sw, (int32_t)sh,
                                     pal ? pal->accent : GUI_COLOR_ACCENT);
    last_draw_x = g_ptr_owner.x;
    last_draw_y = g_ptr_owner.y;
    have_last_draw = 1;
    needs_redraw = 0;
    g_ptr_owner.dirty = 0;
}

void libgui_pointer_pump(void) {
    libgui_event_t ev;
    int32_t ox;
    int32_t oy;
    uint64_t sw = 0;
    uint64_t sh = 0;
    ps2_mouse_drain();
    ox = g_ptr_owner.x;
    oy = g_ptr_owner.y;
    if (libgui_surface_size(&sw, &sh) == 0) {
        libgui_pointer_bounds(sw, sh);
    }
    while (libgui_bridge_poll_event(&ev)) {
        if (ev.type == LIBGUI_EV_MOTION) {
            libgui_pointer_move_delta(ev.dx, ev.dy);
            pointer_owner_update_buttons((uint32_t)ev.button_mask, g_ptr_owner.x, g_ptr_owner.y);
        } else if (ev.type == LIBGUI_EV_BUTTON) {
            libgui_pointer_set_buttons(ev.button_mask);
        }
    }
    libgui_pointer_sync_ps2();
    if (g_ptr_owner.x != ox || g_ptr_owner.y != oy) {
        pointer_owner_mark_cursor_region(ox, oy, g_ptr_owner.x, g_ptr_owner.y);
        if (g_present_hook != 0) {
            g_present_hook();
        }
        last_draw_x = g_ptr_owner.x;
        last_draw_y = g_ptr_owner.y;
        have_last_draw = 1;
        needs_redraw = 0;
        g_ptr_owner.dirty = 0;
        return;
    }
    if (!pointer_overlay_saved() || needs_redraw || g_ptr_owner.dirty) {
        libgui_pointer_draw();
    }
}
