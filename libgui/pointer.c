#include "pointer.h"
#include "bridge.h"
#include "../core/gui.h"
#include "../core/gui/cursor.h"
#include "../drivers/input/ps2_mouse.h"

static int32_t ptr_x;
static int32_t ptr_y;
static uint8_t ptr_buttons;
static uint64_t bound_w;
static uint64_t bound_h;
static int32_t last_draw_x;
static int32_t last_draw_y;
static int have_last_draw;
static int needs_redraw;

static void clamp_pointer(void) {
    int32_t max_x;
    int32_t max_y;
    if (ptr_x < 0) {
        ptr_x = 0;
    }
    if (ptr_y < 0) {
        ptr_y = 0;
    }
    max_x = bound_w > 1ULL ? (int32_t)(bound_w - 1ULL) : 0;
    max_y = bound_h > 1ULL ? (int32_t)(bound_h - 1ULL) : 0;
    if (ptr_x > max_x) {
        ptr_x = max_x;
    }
    if (ptr_y > max_y) {
        ptr_y = max_y;
    }
}

void libgui_pointer_reset(void) {
    ptr_x = 0;
    ptr_y = 0;
    ptr_buttons = 0U;
    bound_w = 0ULL;
    bound_h = 0ULL;
    have_last_draw = 0;
    needs_redraw = 1;
}

void libgui_pointer_bounds(uint64_t width, uint64_t height) {
    bound_w = width;
    bound_h = height;
    clamp_pointer();
}

void libgui_pointer_warp(int32_t x, int32_t y) {
    ptr_x = x;
    ptr_y = y;
    clamp_pointer();
    ps2_mouse_warp(ptr_x, ptr_y);
    needs_redraw = 1;
}

int libgui_pointer_apply_delta(int32_t dx, int32_t dy) {
    ptr_x += dx;
    ptr_y += dy;
    clamp_pointer();
    ps2_mouse_warp(ptr_x, ptr_y);
    needs_redraw = 1;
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
    ptr_buttons = buttons;
}

void libgui_pointer_set_buttons(uint8_t buttons) {
    ptr_buttons = buttons;
}

int32_t libgui_pointer_x(void) {
    return ptr_x;
}

int32_t libgui_pointer_y(void) {
    return ptr_y;
}

uint8_t libgui_pointer_buttons_get(void) {
    return ptr_buttons;
}

void libgui_pointer_invalidate(void) {
    have_last_draw = 0;
    needs_redraw = 1;
}

int libgui_pointer_needs_redraw(void) {
    return needs_redraw || !have_last_draw;
}

void libgui_pointer_sync_ps2(void) {
    if (ps2_mouse_x() != ptr_x || ps2_mouse_y() != ptr_y) {
        ptr_x = ps2_mouse_x();
        ptr_y = ps2_mouse_y();
        clamp_pointer();
        ps2_mouse_warp(ptr_x, ptr_y);
        needs_redraw = 1;
    }
    ptr_buttons = ps2_mouse_buttons();
}

void libgui_pointer_draw(void) {
    uint64_t sw = 0;
    uint64_t sh = 0;
    const struct gui_palette *pal;
    if (have_last_draw && last_draw_x == ptr_x && last_draw_y == ptr_y && pointer_overlay_saved() && !needs_redraw) {
        return;
    }
    if (libgui_surface_size(&sw, &sh) != 0 || sw == 0ULL || sh == 0ULL) {
        return;
    }
    pal = gui_palette();
    pointer_overlay_hide_before_paint((int32_t)sw, (int32_t)sh);
    pointer_overlay_show_after_paint(ptr_x, ptr_y, (int32_t)sw, (int32_t)sh, pal ? pal->accent : GUI_COLOR_ACCENT);
    last_draw_x = ptr_x;
    last_draw_y = ptr_y;
    have_last_draw = 1;
    needs_redraw = 0;
}

void libgui_pointer_pump(void) {
    libgui_event_t ev;
    int32_t ox;
    int32_t oy;
    uint64_t sw = 0;
    uint64_t sh = 0;
    ps2_mouse_drain();
    ox = ptr_x;
    oy = ptr_y;
    if (libgui_surface_size(&sw, &sh) == 0) {
        libgui_pointer_bounds(sw, sh);
    }
    while (libgui_bridge_poll_event(&ev)) {
        if (ev.type == LIBGUI_EV_MOTION) {
            libgui_pointer_move_delta(ev.dx, ev.dy);
            ptr_buttons = ev.button_mask;
        } else if (ev.type == LIBGUI_EV_BUTTON) {
            libgui_pointer_set_buttons(ev.button_mask);
        }
    }
    libgui_pointer_sync_ps2();
    if (ptr_x != ox || ptr_y != oy) {
        (void)damage_add_rect((uint64_t)ox, (uint64_t)oy, GUI_CURSOR_W, GUI_CURSOR_H);
        (void)damage_add_rect((uint64_t)ptr_x, (uint64_t)ptr_y, GUI_CURSOR_W, GUI_CURSOR_H);
        gui_desktop_present_damage();
        last_draw_x = ptr_x;
        last_draw_y = ptr_y;
        have_last_draw = 1;
        needs_redraw = 0;
        return;
    }
    if (!pointer_overlay_saved() || needs_redraw) {
        libgui_pointer_draw();
    }
}
