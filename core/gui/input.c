#include "desktop_internal.h"
#include "widget_internal.h"
#include "../../libgui/libgui.h"

typedef struct {
    int32_t active;
    int32_t win_id;
    int32_t grab_dx;
    int32_t grab_dy;
    int32_t last_x;
    int32_t last_y;
} drag_session_t;

static drag_session_t g_drag_session;

void drag_begin(int32_t win_id, int32_t px, int32_t py) {
    struct gui_window *w = window_slot_active(win_id);
    if (!w) {
        return;
    }
    g_drag_session.active = 1;
    g_drag_session.win_id = win_id;
    g_drag_session.grab_dx = px - (int32_t)w->x;
    g_drag_session.grab_dy = py - (int32_t)w->y;
    g_drag_session.last_x = (int32_t)w->x;
    g_drag_session.last_y = (int32_t)w->y;
}

void drag_update(int32_t px, int32_t py, int32_t min_y, int32_t max_w, int32_t max_h) {
    struct gui_window *w;
    int32_t wh;
    int32_t target_x;
    int32_t target_y;
    int32_t bound_x;
    int32_t bound_y;
    int32_t prev_x;
    int32_t prev_y;
    if (!g_drag_session.active) {
        return;
    }
    w = window_slot_active(g_drag_session.win_id);
    if (!w) {
        g_drag_session.active = 0;
        return;
    }
    wh = window_current_height(w);
    target_x = px - g_drag_session.grab_dx;
    target_y = py - g_drag_session.grab_dy;
    bound_x = max_w - (int32_t)w->w > 0 ? max_w - (int32_t)w->w : 0;
    bound_y = max_h - wh > min_y ? max_h - wh : min_y;
    if (target_x < 0) {
        target_x = 0;
    } else if (target_x > bound_x) {
        target_x = bound_x;
    }
    if (target_y < min_y) {
        target_y = min_y;
    } else if (target_y > bound_y) {
        target_y = bound_y;
    }
    if (target_x == (int32_t)w->x && target_y == (int32_t)w->y) {
        return;
    }
    prev_x = (int32_t)w->x;
    prev_y = (int32_t)w->y;
    w->x = (uint64_t)target_x;
    w->y = (uint64_t)target_y;
    w->maximized = 0U;
    emit_drag_delta_damage(prev_x, prev_y, target_x, target_y, (int32_t)w->w, wh);
    g_drag_session.last_x = target_x;
    g_drag_session.last_y = target_y;
}

void drag_end(void) {
    g_drag_session.active = 0;
    g_drag_session.win_id = -1;
}

void gui_desktop_input_mouse(int32_t x, int32_t y, uint8_t buttons) {
    struct framebuffer_info fb = framebuffer_get_info();
    libgui_taskbar_t bar;
    uint32_t hit;
    uint32_t id = 0U;
    int dock_hit;
    uint8_t pressed;
    uint8_t released;
    uint64_t px;
    uint64_t py;
    if (!desktop_on || !fb.ready) {
        return;
    }
    if (x < 0) {
        x = 0;
    }
    if (y < 0) {
        y = 0;
    }
    if ((uint64_t)x >= fb.width) {
        x = (int32_t)(fb.width - 1ULL);
    }
    if ((uint64_t)y >= fb.height) {
        y = (int32_t)(fb.height - 1ULL);
    }
    px = (uint64_t)x;
    py = (uint64_t)y;
    pressed = (uint8_t)((buttons & 1U) & ~(last_buttons & 1U));
    released = (uint8_t)((last_buttons & 1U) & ~(buttons & 1U));
    if (pressed) {
        libgui_taskbar_layout(&bar, (int32_t)fb.width, (int32_t)fb.height, (int32_t)DESKTOP_DOCK_H, 40, 8);
        dock_hit = libgui_taskbar_hit(&bar, x, y);
        if (dock_hit != LIBGUI_TASKBAR_HIT_NONE) {
            if (dock_hit == LIBGUI_TASKBAR_HIT_TERM) {
                (void)widget_focus_set(term_id);
                (void)widget_raise(term_id);
                gui_desktop_present_damage();
            } else if (dock_hit == LIBGUI_TASKBAR_HIT_SYSMON) {
                (void)widget_focus_set(sys_id);
                (void)widget_raise(sys_id);
                gui_desktop_present_damage();
            } else if (dock_hit == LIBGUI_TASKBAR_HIT_ABOUT) {
                (void)gui_desktop_open("about");
            } else if (dock_hit == LIBGUI_TASKBAR_HIT_THEME) {
                uint32_t next = (gui_theme() + 1U) % 3U;
                (void)gui_desktop_theme_set(next);
            }
        } else {
            hit = gui_hit_test(px, py, &id);
            if (hit != GUI_HIT_NONE) {
                (void)widget_focus_set(id);
                (void)widget_raise(id);
                if (hit == GUI_HIT_CLOSE) {
                    if (id != term_id) {
                        (void)gui_window_close(id);
                        if (id == about_id) {
                            about_id = 0xFFFFFFFFU;
                        }
                    }
                } else if (hit == GUI_HIT_MINIMIZE) {
                    (void)gui_window_minimize(id);
                } else if (hit == GUI_HIT_MAXIMIZE) {
                    (void)gui_window_toggle_max(id);
                } else if (hit == GUI_HIT_TITLE) {
                    dragging = 1U;
                    drag_id = id;
                    drag_begin((int32_t)id, x, y);
                } else if (hit == GUI_HIT_RESIZE) {
                    resizing = 1U;
                    resize_id = id;
                    resize_mx = x;
                    resize_my = y;
                }
                gui_desktop_present_damage();
            } else {
                if (libgui_desktop_hit(&desktop_layer, x, y)) {
                    (void)damage_add_rect(px, py, 1ULL, 1ULL);
                    gui_desktop_present_damage();
                }
            }
        }
    }
    if (dragging && (buttons & 1U) != 0U) {
        drag_update(x, y, (int32_t)DESKTOP_BAR_H, (int32_t)fb.width, (int32_t)fb.height);
        gui_desktop_present_damage();
    }
    if (resizing && (buttons & 1U) != 0U) {
        int32_t dw = x - resize_mx;
        int32_t dh = y - resize_my;
        uint64_t wx;
        uint64_t wy;
        uint64_t ww;
        uint64_t wh;
        if (widget_window_rect(resize_id, &wx, &wy, &ww, &wh) == 0) {
            int32_t nw = (int32_t)ww + dw;
            int32_t nh = (int32_t)wh + dh;
            if (nw < 80) {
                nw = 80;
            }
            if (nh < 48) {
                nh = 48;
            }
            (void)gui_window_resize(resize_id, (uint64_t)nw, (uint64_t)nh);
            resize_mx = x;
            resize_my = y;
            gui_desktop_present_damage();
        }
    }
    if (released) {
        if (dragging) {
            drag_end();
        }
        dragging = 0U;
        resizing = 0U;
    }
    last_buttons = buttons;
}

int gui_desktop_scancode(uint8_t scancode, uint8_t alt) {
    if (!desktop_on) {
        return 0;
    }
    if (scancode == 0x3BU) {
        (void)gui_desktop_theme_set(GUI_THEME_DARK);
        return 1;
    }
    if (scancode == 0x3CU) {
        (void)gui_desktop_theme_set(GUI_THEME_LIGHT);
        return 1;
    }
    if (scancode == 0x3DU) {
        (void)gui_desktop_theme_set(GUI_THEME_HIGH);
        return 1;
    }
    if (scancode == 0x0FU && alt != 0U) {
        (void)gui_window_cycle();
        gui_desktop_present_damage();
        return 1;
    }
    if (scancode == 0x4BU) {
        libgui_pointer_nudge(-8, 0);
        return 1;
    }
    if (scancode == 0x4DU) {
        libgui_pointer_nudge(8, 0);
        return 1;
    }
    if (scancode == 0x48U) {
        libgui_pointer_nudge(0, -8);
        return 1;
    }
    if (scancode == 0x50U) {
        libgui_pointer_nudge(0, 8);
        return 1;
    }
    return 0;
}
