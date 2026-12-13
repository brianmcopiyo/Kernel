#include "desktop_internal.h"
#include "widget_internal.h"
#include "paint.h"
#include "../../libgui/libgui.h"

typedef struct {
    int32_t active;
    int32_t win_id;
    int32_t grab_dx;
    int32_t grab_dy;
    int32_t last_x;
    int32_t last_y;
} drag_session_t;

enum {
    PTR_ACT_NONE = 0,
    PTR_ACT_MOVE = 1,
    PTR_ACT_RESIZE = 2
};

typedef struct {
    int32_t mode;
    int32_t win_id;
    int32_t start_px;
    int32_t start_py;
    int32_t orig_x;
    int32_t orig_y;
    int32_t orig_w;
    int32_t orig_h;
} pointer_action_t;

static drag_session_t g_drag_session;
static pointer_action_t g_ptr_act;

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
    g_ptr_act.mode = PTR_ACT_MOVE;
    g_ptr_act.win_id = win_id;
}

void drag_update(int32_t px, int32_t py, int32_t min_y, int32_t max_w, int32_t max_h) {
    struct gui_window *w;
    int32_t target_x;
    int32_t target_y;
    if (!g_drag_session.active) {
        return;
    }
    w = window_slot_active(g_drag_session.win_id);
    if (!w) {
        g_drag_session.active = 0;
        return;
    }
    target_x = px - g_drag_session.grab_dx;
    target_y = py - g_drag_session.grab_dy;
    drag_move_window_clean(g_drag_session.win_id, target_x, target_y, min_y, max_w, max_h);
    g_drag_session.last_x = (int32_t)w->x;
    g_drag_session.last_y = (int32_t)w->y;
}

void drag_end(void) {
    g_drag_session.active = 0;
    g_drag_session.win_id = -1;
    if (g_ptr_act.mode == PTR_ACT_MOVE) {
        g_ptr_act.mode = PTR_ACT_NONE;
    }
}

void input_release_active_action(int32_t px, int32_t py) {
    (void)px;
    (void)py;
    if (g_drag_session.active || dragging || g_ptr_act.mode == PTR_ACT_MOVE) {
        drag_end();
    }
    dragging = 0U;
    resizing = 0U;
    drag_id = 0U;
    resize_id = 0U;
    g_ptr_act.mode = PTR_ACT_NONE;
    g_ptr_act.win_id = -1;
    g_ptr_act.start_px = 0;
    g_ptr_act.start_py = 0;
    g_ptr_act.orig_x = 0;
    g_ptr_act.orig_y = 0;
    g_ptr_act.orig_w = 0;
    g_ptr_act.orig_h = 0;
}

static void resize_begin(int32_t win_id, int32_t px, int32_t py) {
    struct gui_window *w = window_slot_active(win_id);
    if (!w || w->minimized) {
        return;
    }
    g_ptr_act.mode = PTR_ACT_RESIZE;
    g_ptr_act.win_id = win_id;
    g_ptr_act.start_px = px;
    g_ptr_act.start_py = py;
    g_ptr_act.orig_x = (int32_t)w->x;
    g_ptr_act.orig_y = (int32_t)w->y;
    g_ptr_act.orig_w = (int32_t)w->w;
    g_ptr_act.orig_h = (int32_t)w->h;
    resizing = 1U;
    resize_id = (uint32_t)win_id;
}

static void resize_window_step(int32_t px, int32_t py, int32_t scr_w, int32_t scr_h, int32_t dock_h) {
    struct gui_window *w;
    int32_t old_x;
    int32_t old_y;
    int32_t old_w;
    int32_t old_h;
    int32_t nw;
    int32_t nh;
    int32_t max_w;
    int32_t max_h;
    if (g_ptr_act.mode != PTR_ACT_RESIZE) {
        return;
    }
    w = window_slot_active(g_ptr_act.win_id);
    if (!w || w->minimized) {
        return;
    }
    old_x = (int32_t)w->x;
    old_y = (int32_t)w->y;
    old_w = (int32_t)w->w;
    old_h = window_current_height(w);
    nw = g_ptr_act.orig_w + (px - g_ptr_act.start_px);
    nh = g_ptr_act.orig_h + (py - g_ptr_act.start_py);
    max_w = scr_w - (int32_t)w->x - 4;
    max_h = scr_h - dock_h - 8 - (int32_t)w->y;
    nw = paint_clamp_i32(nw, 160, max_w > 160 ? max_w : 160);
    nh = paint_clamp_i32(nh, 96, max_h > 96 ? max_h : 96);
    if (nw == (int32_t)w->w && nh == (int32_t)w->h) {
        return;
    }
    w->w = (uint64_t)nw;
    w->h = (uint64_t)nh;
    w->maximized = 0U;
    surface_mark_dirty(old_x, old_y, old_w, old_h);
    surface_mark_dirty((int32_t)w->x, (int32_t)w->y, (int32_t)w->w, window_current_height(w));
    if ((uint32_t)g_ptr_act.win_id == term_id) {
        sync_terminal_viewport_preserve_text();
    }
}

static void handle_window_chrome_action(int32_t win_id, uint32_t hit_kind, int32_t px, int32_t py) {
    struct gui_window *w = window_slot_active(win_id);
    if (!w) {
        return;
    }
    (void)widget_focus_set((uint32_t)win_id);
    (void)widget_raise((uint32_t)win_id);
    if (hit_kind == GUI_HIT_CLOSE) {
        if ((uint32_t)win_id != term_id) {
            (void)gui_window_close((uint32_t)win_id);
            if ((uint32_t)win_id == about_id) {
                about_id = 0xFFFFFFFFU;
            }
        }
        return;
    }
    if (hit_kind == GUI_HIT_MINIMIZE) {
        (void)gui_window_minimize((uint32_t)win_id);
        return;
    }
    if (hit_kind == GUI_HIT_MAXIMIZE) {
        (void)gui_window_toggle_max((uint32_t)win_id);
        return;
    }
    if (hit_kind == GUI_HIT_RESIZE && !w->minimized) {
        resize_begin(win_id, px, py);
        return;
    }
    if (hit_kind == GUI_HIT_TITLE) {
        dragging = 1U;
        drag_id = (uint32_t)win_id;
        drag_begin(win_id, px, py);
    }
}

static void dock_activate_window(uint32_t id) {
    struct gui_window *w = window_slot_active((int32_t)id);
    if (w && w->minimized) {
        (void)gui_window_minimize(id);
    }
    (void)widget_focus_set(id);
    (void)widget_raise(id);
    gui_desktop_present_damage();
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
                dock_activate_window(term_id);
            } else if (dock_hit == LIBGUI_TASKBAR_HIT_SYSMON) {
                dock_activate_window(sys_id);
            } else if (dock_hit == LIBGUI_TASKBAR_HIT_ABOUT) {
                (void)gui_desktop_open("about");
            } else if (dock_hit == LIBGUI_TASKBAR_HIT_THEME) {
                uint32_t next = (gui_theme() + 1U) % 3U;
                (void)gui_desktop_theme_set(next);
            }
        } else {
            hit = gui_hit_test(px, py, &id);
            if (hit != GUI_HIT_NONE && id < GUI_WINDOW_MAX) {
                handle_window_chrome_action((int32_t)id, hit, x, y);
                gui_desktop_present_damage();
            } else {
                if (libgui_desktop_hit(&desktop_layer, x, y)) {
                    (void)damage_add_rect(px, py, 1ULL, 1ULL);
                    gui_desktop_present_damage();
                }
            }
        }
    }
    if ((dragging || g_ptr_act.mode == PTR_ACT_MOVE) && (buttons & 1U) != 0U) {
        drag_update(x, y, (int32_t)DESKTOP_BAR_H, (int32_t)fb.width, (int32_t)fb.height);
        gui_desktop_present_damage();
    }
    if ((resizing || g_ptr_act.mode == PTR_ACT_RESIZE) && (buttons & 1U) != 0U) {
        resize_window_step(x, y, (int32_t)fb.width, (int32_t)fb.height, (int32_t)DESKTOP_DOCK_H);
        gui_desktop_present_damage();
    }
    if (released) {
        input_release_active_action(x, y);
    }
    last_buttons = buttons;
}

int gui_desktop_scancode(uint8_t scancode, uint8_t alt) {
    if (!desktop_on) {
        return 0;
    }
    if (scancode == 0x01U) {
        input_release_active_action(libgui_pointer_x(), libgui_pointer_y());
        return 1;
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
