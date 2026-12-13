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
}

int libgui_pointer_apply_delta(int32_t dx, int32_t dy) {
    ptr_x += dx;
    ptr_y += dy;
    clamp_pointer();
    ps2_mouse_warp(ptr_x, ptr_y);
    return 0;
}

static void flush_pointer_move(int moved) {
    uint64_t ox;
    uint64_t oy;
    if (!moved) {
        libgui_pointer_draw();
        return;
    }
    ox = gui_cursor_x();
    oy = gui_cursor_y();
    gui_cursor_restore_under();
    (void)damage_add_rect(ox, oy, GUI_CURSOR_W, GUI_CURSOR_H);
    (void)damage_add_rect((uint64_t)ptr_x, (uint64_t)ptr_y, GUI_CURSOR_W, GUI_CURSOR_H);
    have_last_draw = 0;
    gui_desktop_present_damage();
}

void libgui_pointer_nudge(int32_t dx, int32_t dy) {
    (void)libgui_pointer_apply_delta(dx, dy);
    flush_pointer_move(1);
}

void libgui_pointer_buttons(uint8_t buttons) {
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
}

void libgui_pointer_draw(void) {
    uint64_t x = (uint64_t)ptr_x;
    uint64_t y = (uint64_t)ptr_y;
    if (have_last_draw && last_draw_x == ptr_x && last_draw_y == ptr_y) {
        if (gui_cursor_visible() == 0U) {
            (void)gui_cursor_set(x, y);
        }
        return;
    }
    (void)gui_cursor_move(x, y);
    last_draw_x = ptr_x;
    last_draw_y = ptr_y;
    have_last_draw = 1;
}

int libgui_pointer_pump(void) {
    struct libgui_event ev;
    int moved = 0;
    uint64_t sw = 0;
    uint64_t sh = 0;
    ps2_mouse_drain();
    if (libgui_surface_size(&sw, &sh) == 0) {
        libgui_pointer_bounds(sw, sh);
    }
    while (libgui_event_poll(&ev)) {
        if (ev.kind == LIBGUI_EV_MOTION) {
            ptr_x = ev.x;
            ptr_y = ev.y;
            clamp_pointer();
            ps2_mouse_warp(ptr_x, ptr_y);
            ptr_buttons = ev.buttons;
            moved = 1;
        } else if (ev.kind == LIBGUI_EV_BUTTON) {
            ptr_buttons = ev.buttons;
            moved = 1;
        }
    }
    if (ps2_mouse_x() != ptr_x || ps2_mouse_y() != ptr_y) {
        ptr_x = ps2_mouse_x();
        ptr_y = ps2_mouse_y();
        clamp_pointer();
        ps2_mouse_warp(ptr_x, ptr_y);
        moved = 1;
    }
    ptr_buttons = ps2_mouse_buttons();
    flush_pointer_move(moved);
    return moved;
}
