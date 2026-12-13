#include "desktop_internal.h"
#include "../../libgui/libgui.h"

int desktop_on;
uint32_t term_id;
uint32_t sys_id;
uint32_t about_id;
uint32_t drag_id;
uint32_t dragging;
int32_t drag_mx;
int32_t drag_my;
uint8_t last_buttons;
uint64_t last_tick_paint;

void gui_desktop_present(void) {
    struct framebuffer_info fb = framebuffer_get_info();
    if (!desktop_on || !fb.ready) {
        return;
    }
    gui_cursor_restore_under();
    paint_wallpaper(fb.width, fb.height);
    paint_top_bar(fb.width);
    paint_sysmon(fb.width, fb.height);
    if (about_id != 0xFFFFFFFFU) {
        paint_about();
    }
    bind_terminal();
    paint_dock(fb.width, fb.height);
    libgui_pointer_bounds(fb.width, fb.height);
    libgui_pointer_draw();
}

void desktop_glyph_before(void) {
    gui_cursor_restore_under();
}

void desktop_glyph_after(void) {
    gui_cursor_draw_overlay();
}

int gui_desktop_start(void) {
    struct framebuffer_info fb;
    if (!gpu_fb_ready()) {
        desktop_on = 0;
        return -1;
    }
    fb = framebuffer_get_info();
    desktop_on = 1;
    dragging = 0U;
    last_buttons = 0U;
    last_tick_paint = pit_get_ticks();
    libgui_init();
    libgui_pointer_bounds(fb.width, fb.height);
    libgui_pointer_warp((int32_t)(fb.width / 2ULL), (int32_t)(fb.height / 2ULL));
    (void)font_set_spacing(2ULL, 8ULL, 14ULL);
    layout_windows(fb.width, fb.height);
    console_set_glyph_hooks(desktop_glyph_before, desktop_glyph_after);
    gui_desktop_present();
    console_set_framebuffer_output(1);
    return 0;
}

int gui_desktop_active(void) {
    return desktop_on;
}

int gui_desktop_theme_set(uint32_t theme) {
    if (gui_set_theme(theme) != 0) {
        return -1;
    }
    if (desktop_on) {
        gui_desktop_present();
    }
    return 0;
}

int gui_desktop_open(const char *name) {
    struct framebuffer_info fb = framebuffer_get_info();
    if (!desktop_on) {
        return -1;
    }
    if (!name) {
        return -1;
    }
    if (name[0] == 't') {
        (void)widget_focus_set(term_id);
        (void)widget_raise(term_id);
        gui_desktop_present();
        return 0;
    }
    if (name[0] == 's') {
        (void)widget_focus_set(sys_id);
        (void)widget_raise(sys_id);
        gui_desktop_present();
        return 0;
    }
    if (name[0] == 'a') {
        if (widget_window_rect(about_id, 0, 0, 0, 0) != 0) {
            if (widget_window_open(fb.width / 4ULL, fb.height / 4ULL, 280ULL, 120ULL) == 0) {
                about_id = widget_window_count() > 0U ? widget_window_count() - 1U : 2U;
            }
        }
        (void)widget_focus_set(about_id);
        (void)widget_raise(about_id);
        gui_desktop_present();
        return 0;
    }
    return -1;
}

int gui_desktop_focus(uint32_t id) {
    if (widget_focus_set(id) != 0) {
        return -1;
    }
    (void)widget_raise(id);
    if (desktop_on) {
        gui_desktop_present();
    }
    return 0;
}

void gui_desktop_tick(void) {
    uint64_t now;
    if (!desktop_on) {
        return;
    }
    now = pit_get_ticks();
    if (now - last_tick_paint >= 100ULL) {
        struct framebuffer_info fb = framebuffer_get_info();
        last_tick_paint = now;
        gui_cursor_restore_under();
        paint_top_bar(fb.width);
        paint_sysmon(fb.width, fb.height);
        gui_cursor_draw_overlay();
    }
}
