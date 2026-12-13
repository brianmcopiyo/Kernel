#include "desktop_internal.h"
#include "../termout.h"

int desktop_on;
uint32_t term_id;
uint32_t sys_id;
uint32_t about_id;
uint32_t drag_id;
uint32_t dragging;
uint32_t resize_id;
uint32_t resizing;
int32_t drag_mx;
int32_t drag_my;
int32_t resize_mx;
int32_t resize_my;
uint8_t last_buttons;
uint64_t last_tick_paint;
libgui_desktop_t desktop_layer;
static int present_busy;

int desktop_window_intersects(uint32_t id) {
    uint64_t x;
    uint64_t y;
    uint64_t w;
    uint64_t h;
    if (widget_window_rect(id, &x, &y, &w, &h) != 0) {
        return 0;
    }
    if (damage_is_full() || damage_rect_count() <= 0) {
        return 1;
    }
    return damage_intersects(x, y, w, h);
}

void desktop_console_damage(uint64_t x, uint64_t y, uint64_t w, uint64_t h) {
    (void)damage_add_rect(x, y, w, h);
}

static void desktop_termout_row(uint32_t row) {
    uint64_t x;
    uint64_t y;
    uint64_t w;
    uint64_t h;
    uint64_t lead;
    console_get_viewport(&x, &y, &w, &h);
    lead = font_line_leading();
    if (lead == 0ULL) {
        lead = 14ULL;
    }
    (void)damage_add_rect(x, y + ((uint64_t)row * lead), w, lead);
}

static int32_t gpu_screen_width(void) {
    struct framebuffer_info fb = framebuffer_get_info();
    return fb.ready ? (int32_t)fb.width : 0;
}

static int32_t gpu_screen_height(void) {
    struct framebuffer_info fb = framebuffer_get_info();
    return fb.ready ? (int32_t)fb.height : 0;
}

static int desktop_is_active(void) {
    return desktop_on;
}

static void desktop_paint_pass(struct framebuffer_info fb, int full) {
    int32_t sw = (int32_t)fb.width;
    int32_t sh = (int32_t)fb.height;
    int32_t i;
    int32_t count;
    if (full || damage_is_full()) {
        paint_damage_span(0, 0, sw, sh);
        return;
    }
    count = damage_rect_count();
    for (i = 0; i < count; i++) {
        int32_t dx = 0;
        int32_t dy = 0;
        int32_t dw = 0;
        int32_t dh = 0;
        if (damage_get_rect(i, &dx, &dy, &dw, &dh)) {
            paint_damage_span(dx, dy, dw, dh);
        }
    }
}

void gui_desktop_present(void) {
    struct framebuffer_info fb = framebuffer_get_info();
    if (!desktop_on || !fb.ready || present_busy) {
        return;
    }
    present_busy = 1;
    libgui_desktop_init(&desktop_layer, 0, 0, (int32_t)fb.width, (int32_t)fb.height);
    libgui_desktop_set_palette(&desktop_layer, col_desktop(), rgb(30, 41, 59), col_accent());
    damage_clear();
    (void)damage_add_rect(0ULL, 0ULL, fb.width, fb.height);
    cursor_begin_paint((int32_t)fb.width, (int32_t)fb.height);
    damage_begin();
    desktop_paint_pass(fb, 1);
    damage_end();
    libgui_pointer_bounds(fb.width, fb.height);
    cursor_end_paint(libgui_pointer_x(), libgui_pointer_y(), (int32_t)fb.width, (int32_t)fb.height, current_cursor_accent());
    present_busy = 0;
}

void gui_desktop_present_damage(void) {
    int32_t count;
    int32_t full;
    int32_t ptr_dirty;
    int32_t fb_w;
    int32_t fb_h;
    int32_t i;
    if (!desktop_is_active() || present_busy) {
        return;
    }
    count = damage_rect_count();
    full = damage_is_full();
    ptr_dirty = libgui_pointer_needs_redraw();
    if (count <= 0 && !full) {
        if (ptr_dirty) {
            libgui_pointer_draw();
        }
        return;
    }
    (void)ptr_dirty;
    fb_w = gpu_screen_width();
    fb_h = gpu_screen_height();
    if (fb_w <= 0 || fb_h <= 0) {
        return;
    }
    present_busy = 1;
    libgui_desktop_init(&desktop_layer, 0, 0, fb_w, fb_h);
    libgui_desktop_set_palette(&desktop_layer, col_desktop(), rgb(30, 41, 59), col_accent());
    cursor_begin_paint(fb_w, fb_h);
    if (full) {
        paint_damage_span(0, 0, fb_w, fb_h);
    } else {
        for (i = 0; i < count; i++) {
            int32_t dx = 0;
            int32_t dy = 0;
            int32_t dw = 0;
            int32_t dh = 0;
            if (damage_get_rect(i, &dx, &dy, &dw, &dh)) {
                paint_damage_span(dx, dy, dw, dh);
            }
        }
    }
    damage_clear();
    cursor_end_paint(libgui_pointer_x(), libgui_pointer_y(), fb_w, fb_h, current_cursor_accent());
    present_busy = 0;
}

void desktop_glyph_before(void) {
    gui_cursor_restore_under();
}

void desktop_glyph_after(void) {
    if (!present_busy) {
        gui_cursor_draw_overlay();
    }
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
    resizing = 0U;
    last_buttons = 0U;
    last_tick_paint = pit_get_ticks();
    libgui_init();
    libgui_desktop_init(&desktop_layer, 0, 0, (int32_t)fb.width, (int32_t)fb.height);
    libgui_pointer_bounds(fb.width, fb.height);
    libgui_pointer_warp((int32_t)(fb.width / 2ULL), (int32_t)(fb.height / 2ULL));
    (void)font_set_spacing(2ULL, 8ULL, 14ULL);
    layout_windows(fb.width, fb.height);
    console_set_glyph_hooks(desktop_glyph_before, desktop_glyph_after);
    console_set_glyph_occlude(box_intersects_top_occluder);
    console_set_damage_hook(desktop_console_damage);
    termout_set_row_hook(desktop_termout_row);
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
        gui_desktop_present_damage();
        return 0;
    }
    if (name[0] == 's') {
        (void)widget_focus_set(sys_id);
        (void)widget_raise(sys_id);
        gui_desktop_present_damage();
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
        gui_desktop_present_damage();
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
        gui_desktop_present_damage();
    }
    return 0;
}

void gui_desktop_tick(void) {
    uint64_t now;
    struct framebuffer_info fb;
    uint64_t x;
    uint64_t y;
    uint64_t w;
    uint64_t h;
    if (!desktop_on) {
        return;
    }
    now = pit_get_ticks();
    if (now - last_tick_paint < 100ULL) {
        return;
    }
    last_tick_paint = now;
    fb = framebuffer_get_info();
    (void)damage_add_rect(fb.width > 160ULL ? fb.width - 160ULL : 0ULL, 4ULL, 150ULL, 16ULL);
    if (widget_window_rect(sys_id, &x, &y, &w, &h) == 0) {
        uint64_t lead = font_line_leading();
        if (lead == 0ULL) {
            lead = 14ULL;
        }
        (void)damage_add_rect(x + DESKTOP_PAD, y + GUI_TITLE_PX + 8ULL + lead * 2ULL, w > 24ULL ? w - 24ULL : w, lead);
    }
    gui_desktop_present_damage();
}
