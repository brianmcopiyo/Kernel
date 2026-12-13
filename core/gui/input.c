#include "desktop_internal.h"
#include "../../libgui/libgui.h"

void gui_desktop_input_mouse(int32_t x, int32_t y, uint8_t buttons) {
    struct framebuffer_info fb = framebuffer_get_info();
    struct libgui_taskbar bar;
    uint32_t hit;
    uint32_t id = 0U;
    uint32_t dock_hit;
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
        libgui_taskbar_layout(&bar, fb.width, fb.height, DESKTOP_DOCK_H);
        dock_hit = libgui_taskbar_hit(&bar, px, py);
        if (dock_hit == LIBGUI_TASKBAR_TERM) {
            (void)widget_focus_set(term_id);
            (void)widget_raise(term_id);
            gui_desktop_present_damage();
        } else if (dock_hit == LIBGUI_TASKBAR_SYS) {
            (void)widget_focus_set(sys_id);
            (void)widget_raise(sys_id);
            gui_desktop_present_damage();
        } else if (dock_hit == LIBGUI_TASKBAR_THEME) {
            uint32_t next = (gui_theme() + 1U) % 3U;
            (void)gui_desktop_theme_set(next);
        }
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
                drag_mx = x;
                drag_my = y;
            }
            gui_desktop_present_damage();
        }
    }
    if (dragging && (buttons & 1U) != 0U) {
        int32_t dx = x - drag_mx;
        int32_t dy = y - drag_my;
        uint64_t wx;
        uint64_t wy;
        uint64_t ww;
        uint64_t wh;
        if (widget_window_rect(drag_id, &wx, &wy, &ww, &wh) == 0) {
            int32_t nx = (int32_t)wx + dx;
            int32_t ny = (int32_t)wy + dy;
            if (nx < 0) {
                nx = 0;
            }
            if (ny < (int32_t)DESKTOP_BAR_H) {
                ny = (int32_t)DESKTOP_BAR_H;
            }
            (void)gui_window_move(drag_id, (uint64_t)nx, (uint64_t)ny);
            drag_mx = x;
            drag_my = y;
            gui_desktop_present_damage();
        }
    }
    if (released) {
        dragging = 0U;
    }
    last_buttons = buttons;
}

int gui_desktop_scancode(uint8_t scancode, uint8_t alt) {
    struct framebuffer_info fb;
    uint64_t cx;
    uint64_t cy;
    if (!desktop_on) {
        return 0;
    }
    fb = framebuffer_get_info();
    cx = gui_cursor_x();
    cy = gui_cursor_y();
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
        if (cx >= 8ULL) {
            cx -= 8ULL;
        }
        (void)gui_cursor_move(cx, cy);
        return 1;
    }
    if (scancode == 0x4DU) {
        if (cx + 8ULL < fb.width) {
            cx += 8ULL;
        }
        (void)gui_cursor_move(cx, cy);
        return 1;
    }
    if (scancode == 0x48U) {
        if (cy >= 8ULL) {
            cy -= 8ULL;
        }
        (void)gui_cursor_move(cx, cy);
        return 1;
    }
    if (scancode == 0x50U) {
        if (cy + 8ULL < fb.height) {
            cy += 8ULL;
        }
        (void)gui_cursor_move(cx, cy);
        return 1;
    }
    return 0;
}
