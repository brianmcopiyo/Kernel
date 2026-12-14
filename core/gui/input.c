#include "desktop_internal.h"
#include "widget_internal.h"
#include "paint.h"
#include "../../libgui/libgui.h"

enum {
    MANIP_NONE = 0,
    MANIP_MOVE = 1,
    MANIP_RESIZE = 2
};

typedef struct {
    int32_t active_mode;
    int32_t target_win_id;
    int32_t anchor_px;
    int32_t anchor_py;
    int32_t saved_x;
    int32_t saved_y;
    int32_t saved_w;
    int32_t saved_h;
    int32_t grab_dx;
    int32_t grab_dy;
} modal_manip_state_t;

static modal_manip_state_t g_manip;

void cancel_window_manipulation_if_active(int32_t revert_geometry) {
    struct gui_window *w;
    int32_t win_id;
    if (g_manip.active_mode == 0) {
        return;
    }
    win_id = g_manip.target_win_id;
    w = window_slot_active(win_id);
    if (w && revert_geometry) {
        mark_window_with_border_dirty(w);
        mark_overlapping_windows_dirty(win_id);
        w->x = (uint64_t)g_manip.saved_x;
        w->y = (uint64_t)g_manip.saved_y;
        w->w = (uint64_t)g_manip.saved_w;
        w->h = (uint64_t)g_manip.saved_h;
        mark_window_with_border_dirty(w);
        mark_overlapping_windows_dirty(win_id);
        if ((uint32_t)win_id == term_id) {
            sync_terminal_viewport_preserve_text();
        }
    } else if (w) {
        mark_window_with_border_dirty(w);
        mark_overlapping_windows_dirty(win_id);
    }
    g_manip.active_mode = MANIP_NONE;
    g_manip.target_win_id = -1;
    dragging = 0U;
    resizing = 0U;
    drag_id = 0U;
    resize_id = 0U;
    libgui_pointer_invalidate();
}

void input_commit_or_abort_on_slot_change(int32_t changed_win_id) {
    struct gui_window *act_w;
    if (g_manip.active_mode == MANIP_NONE) {
        return;
    }
    act_w = window_slot_active(g_manip.target_win_id);
    if (!act_w || act_w->minimized || g_manip.target_win_id == changed_win_id) {
        mark_window_with_border_dirty(act_w);
        if (act_w) {
            mark_overlapping_windows_dirty(g_manip.target_win_id);
        }
        g_manip.active_mode = MANIP_NONE;
        g_manip.target_win_id = -1;
        dragging = 0U;
        resizing = 0U;
        drag_id = 0U;
        resize_id = 0U;
        libgui_pointer_invalidate();
    }
}

void drag_begin(int32_t win_id, int32_t px, int32_t py) {
    struct gui_window *w = window_slot_active(win_id);
    if (!w) {
        return;
    }
    g_manip.active_mode = MANIP_MOVE;
    g_manip.target_win_id = win_id;
    g_manip.anchor_px = px;
    g_manip.anchor_py = py;
    g_manip.saved_x = (int32_t)w->x;
    g_manip.saved_y = (int32_t)w->y;
    g_manip.saved_w = (int32_t)w->w;
    g_manip.saved_h = (int32_t)w->h;
    g_manip.grab_dx = px - (int32_t)w->x;
    g_manip.grab_dy = py - (int32_t)w->y;
    dragging = 1U;
    drag_id = (uint32_t)win_id;
}

void drag_update(int32_t px, int32_t py, int32_t min_y, int32_t max_w, int32_t max_h) {
    struct gui_window *w;
    int32_t target_x;
    int32_t target_y;
    if (g_manip.active_mode != MANIP_MOVE) {
        return;
    }
    w = window_slot_active(g_manip.target_win_id);
    if (!w) {
        cancel_window_manipulation_if_active(0);
        return;
    }
    target_x = px - g_manip.grab_dx;
    target_y = py - g_manip.grab_dy;
    drag_move_window_clean(g_manip.target_win_id, target_x, target_y, min_y, max_w, max_h);
}

void drag_end(void) {
    cancel_window_manipulation_if_active(0);
}

void input_release_active_action(int32_t px, int32_t py) {
    (void)px;
    (void)py;
    cancel_window_manipulation_if_active(0);
}

static void resize_begin(int32_t win_id, int32_t px, int32_t py) {
    struct gui_window *w = window_slot_active(win_id);
    if (!w || w->minimized) {
        return;
    }
    g_manip.active_mode = MANIP_RESIZE;
    g_manip.target_win_id = win_id;
    g_manip.anchor_px = px;
    g_manip.anchor_py = py;
    g_manip.saved_x = (int32_t)w->x;
    g_manip.saved_y = (int32_t)w->y;
    g_manip.saved_w = (int32_t)w->w;
    g_manip.saved_h = (int32_t)w->h;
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
    if (g_manip.active_mode != MANIP_RESIZE) {
        return;
    }
    w = window_slot_active(g_manip.target_win_id);
    if (!w || w->minimized) {
        cancel_window_manipulation_if_active(0);
        return;
    }
    old_x = (int32_t)w->x;
    old_y = (int32_t)w->y;
    old_w = (int32_t)w->w;
    old_h = window_current_height(w);
    nw = g_manip.saved_w + (px - g_manip.anchor_px);
    nh = g_manip.saved_h + (py - g_manip.anchor_py);
    max_w = scr_w - (int32_t)w->x - 4;
    max_h = scr_h - dock_h - 8 - (int32_t)w->y;
    nw = paint_clamp_i32(nw, 160, max_w > 160 ? max_w : 160);
    nh = paint_clamp_i32(nh, 96, max_h > 96 ? max_h : 96);
    if (nw == (int32_t)w->w && nh == (int32_t)w->h) {
        return;
    }
    surface_mark_dirty(old_x - 2, old_y - 2, old_w + 4, old_h + 4);
    mark_overlapping_windows_dirty(g_manip.target_win_id);
    w->w = (uint64_t)nw;
    w->h = (uint64_t)nh;
    w->maximized = 0U;
    mark_window_with_border_dirty(w);
    mark_overlapping_windows_dirty(g_manip.target_win_id);
    if ((uint32_t)g_manip.target_win_id == term_id) {
        sync_terminal_viewport_preserve_text();
    }
}

static void handle_window_chrome_action(int32_t win_id, uint32_t hit_kind, int32_t px, int32_t py) {
    struct gui_window *w = window_slot_active(win_id);
    if (!w) {
        return;
    }
    if (g_manip.active_mode != MANIP_NONE && g_manip.target_win_id != win_id) {
        cancel_window_manipulation_if_active(1);
    }
    (void)widget_focus_set((uint32_t)win_id);
    (void)widget_raise((uint32_t)win_id);
    if (hit_kind == GUI_HIT_CLOSE) {
        if ((uint32_t)win_id != term_id) {
            close_window_and_refocus(win_id);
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
        drag_begin(win_id, px, py);
    }
}

static void dock_activate_window(uint32_t id) {
    struct gui_window *w = window_slot_active((int32_t)id);
    if (!w) {
        return;
    }
    if (g_manip.active_mode != MANIP_NONE) {
        cancel_window_manipulation_if_active(1);
    }
    if (w->minimized) {
        (void)gui_window_minimize(id);
    }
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
        desktop_dock_prepare(&bar, (int32_t)fb.width, (int32_t)fb.height);
        dock_hit = libgui_taskbar_hit(&bar, x, y);
        if (dock_hit != LIBGUI_TASKBAR_HIT_NONE) {
            if (dock_hit == DESKTOP_DOCK_ITEM_TERM) {
                dock_activate_window(term_id);
            } else if (dock_hit == DESKTOP_DOCK_ITEM_SYSMON) {
                dock_activate_window(sys_id);
            } else if (dock_hit == DESKTOP_DOCK_ITEM_ABOUT) {
                (void)gui_desktop_open("about");
            } else if (dock_hit == DESKTOP_DOCK_ITEM_THEME) {
                uint32_t next = (gui_theme() + 1U) % 3U;
                (void)gui_desktop_theme_set(next);
            }
        } else {
            hit = gui_hit_test(px, py, &id);
            if (hit != GUI_HIT_NONE && id < GUI_WINDOW_MAX) {
                handle_window_chrome_action((int32_t)id, hit, x, y);
                gui_desktop_present_damage();
            } else {
                if (g_manip.active_mode != MANIP_NONE) {
                    cancel_window_manipulation_if_active(1);
                }
                if (libgui_desktop_hit(&desktop_layer, x, y)) {
                    (void)damage_add_rect(px, py, 1ULL, 1ULL);
                    gui_desktop_present_damage();
                }
            }
        }
    }
    if (g_manip.active_mode == MANIP_MOVE && (buttons & 1U) != 0U) {
        drag_update(x, y, (int32_t)DESKTOP_BAR_H, (int32_t)fb.width, (int32_t)fb.height);
        gui_desktop_present_damage();
    }
    if (g_manip.active_mode == MANIP_RESIZE && (buttons & 1U) != 0U) {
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
        cancel_window_manipulation_if_active(1);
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
        if (g_manip.active_mode != MANIP_NONE) {
            cancel_window_manipulation_if_active(1);
        }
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
