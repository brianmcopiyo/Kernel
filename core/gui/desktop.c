#include "desktop_internal.h"
#include "widget_internal.h"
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
static libgui_frame_pace_t g_frame_pace;

void desktop_pointer_mark_dirty(int32_t old_x, int32_t old_y, int32_t new_x, int32_t new_y) {
    surface_mark_dirty(old_x - 2, old_y - 2, 12, 12);
    if (new_x != old_x || new_y != old_y) {
        surface_mark_dirty(new_x - 2, new_y - 2, 12, 12);
    }
}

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

static uint32_t count_active_ui_components(void) {
    uint32_t count = 2U;
    int32_t i;
    for (i = 0; i < (int32_t)GUI_WINDOW_MAX; i++) {
        struct gui_window *w = window_slot_active(i);
        if (w && !w->minimized) {
            count += 1U;
        }
    }
    return count;
}

void gui_desktop_flush_frame_clean(libgui_frame_pace_t *pace) {
    int32_t fb_w;
    int32_t fb_h;
    uint32_t done_units;
    if (!desktop_is_active() || present_busy) {
        return;
    }
    fb_w = gpu_screen_width();
    fb_h = gpu_screen_height();
    if (fb_w <= 0 || fb_h <= 0) {
        return;
    }
    present_busy = 1;
    libgui_desktop_init(&desktop_layer, 0, 0, fb_w, fb_h);
    libgui_desktop_set_palette(&desktop_layer, col_desktop(), rgb(30, 41, 59), col_accent());
    cursor_restore_before_draw(fb_w, fb_h);
    done_units = 0U;
    if (damage_is_full()) {
        paint_damage_span_ex(0, 0, fb_w, fb_h, 1);
        damage_clear();
        done_units += 4U;
    } else {
        int32_t i = 0;
        while (i < damage_rect_count()) {
            int32_t dx = 0;
            int32_t dy = 0;
            int32_t dw = 0;
            int32_t dh = 0;
            if (i > 0 && pace && !libgui_frame_pace_within_budget(pace, pit_get_ticks(), done_units)) {
                break;
            }
            if (damage_get_rect_struct(i, &dx, &dy, &dw, &dh)) {
                paint_damage_span_ex(dx, dy, dw, dh, 0);
                (void)damage_consume_rect(i);
                done_units += 1U;
            } else {
                i += 1;
            }
        }
    }
    cursor_ensure_visible();
    cursor_save_and_draw(libgui_pointer_x(), libgui_pointer_y(), fb_w, fb_h, current_cursor_accent());
    present_busy = 0;
}

void gui_desktop_flush_frame(libgui_frame_pace_t *pace) {
    gui_desktop_flush_frame_clean(pace);
}

void gui_desktop_present_budgeted(libgui_frame_pace_t *pace) {
    gui_desktop_flush_frame(pace);
}

void gui_desktop_flush_budgeted(uint64_t frame_start_tick, uint64_t frame_budget_ticks, uint32_t active) {
    g_frame_pace.frame_start_tick = frame_start_tick;
    g_frame_pace.frame_budget_ticks = frame_budget_ticks;
    libgui_frame_pace_set_active_components(&g_frame_pace, active);
    gui_desktop_flush_frame(&g_frame_pace);
}

void gui_desktop_frame_step(uint64_t now_tick, uint64_t pit_hz) {
    int32_t has_damage;
    int32_t ptr_moved;
    uint32_t left;
    uint32_t active;
    if (!desktop_is_active()) {
        return;
    }
    if (!g_frame_pace.initialized || g_frame_pace.frame_period_ticks == 0ULL) {
        libgui_frame_pace_init(&g_frame_pace, pit_hz, 60ULL);
    }
    active = count_active_ui_components();
    libgui_frame_pace_set_active_components(&g_frame_pace, active);
    has_damage = damage_is_full() || damage_rect_count() > 0;
    ptr_moved = libgui_pointer_needs_redraw();
    if (!has_damage && !ptr_moved) {
        return;
    }
    if (!has_damage && ptr_moved) {
        libgui_pointer_draw();
        return;
    }
    if (!libgui_frame_pace_due(&g_frame_pace, now_tick)) {
        return;
    }
    libgui_frame_pace_begin(&g_frame_pace, now_tick);
    gui_desktop_flush_budgeted(g_frame_pace.frame_start_tick, g_frame_pace.frame_budget_ticks, active);
    left = damage_is_full() ? 1U : (uint32_t)damage_rect_count();
    libgui_frame_pace_end(&g_frame_pace, pit_get_ticks(), left);
}

void gui_desktop_present_damage(void) {
    gui_desktop_frame_step(pit_get_ticks(), (uint64_t)pit_get_frequency());
}

void gui_desktop_tick_overlap_safe(uint64_t now_tick) {
    int32_t sw;
    int32_t sh;
    struct gui_window *sys;
    static int32_t last_dock_slot = -2;
    int32_t dock_slot;
    if (!desktop_is_active()) {
        return;
    }
    if ((now_tick % 100ULL) != 0ULL) {
        return;
    }
    if (now_tick - last_tick_paint < 100ULL) {
        return;
    }
    last_tick_paint = now_tick;
    sw = gpu_screen_width();
    sh = gpu_screen_height();
    (void)sh;
    if (sw > 268) {
        surface_mark_dirty(sw - 268, 0, 268, (int32_t)DESKTOP_BAR_H + 2);
    } else if (sw > 0) {
        surface_mark_dirty(0, 0, sw, (int32_t)DESKTOP_BAR_H + 2);
    }
    dock_slot = active_focused_dock_slot();
    if (dock_slot != last_dock_slot) {
        desktop_mark_dock_dirty();
        last_dock_slot = dock_slot;
    }
    sys = window_slot_active((int32_t)sys_id);
    if (sys && !sys->minimized) {
        int32_t cx = (int32_t)sys->x + 8;
        int32_t cy = (int32_t)sys->y + (int32_t)GUI_TITLE_PX + 8;
        int32_t cw = (int32_t)sys->w - 16;
        int32_t ch = 96;
        int32_t client_h = window_current_height(sys) - (int32_t)GUI_TITLE_PX - 16;
        if (ch > client_h) {
            ch = client_h;
        }
        if (cw > 0 && ch > 0) {
            surface_mark_dirty(cx, cy, cw, ch);
            mark_overlapping_intersection_dirty((int32_t)sys_id);
        }
    }
}

void gui_desktop_tick_scoped(uint64_t now_tick) {
    gui_desktop_tick_overlap_safe(now_tick);
}

void gui_desktop_tick_periodic(uint64_t now_tick) {
    gui_desktop_tick_overlap_safe(now_tick);
}

void gui_desktop_idle_step(void) {
    uint64_t now;
    uint64_t hz;
    uint32_t active;
    if (!desktop_is_active()) {
        return;
    }
    now = pit_get_ticks();
    hz = (uint64_t)pit_get_frequency();
    if (!g_frame_pace.initialized) {
        libgui_frame_pace_init(&g_frame_pace, hz, 60ULL);
    }
    libgui_pointer_pump();
    gui_desktop_input_mouse(libgui_pointer_x(), libgui_pointer_y(), libgui_pointer_buttons_get());
    gui_desktop_tick_periodic(now);
    if (libgui_frame_pace_due(&g_frame_pace, now)) {
        int32_t has_damage = damage_is_full() || damage_rect_count() > 0;
        int32_t ptr_moved = libgui_pointer_needs_redraw();
        if (!has_damage && ptr_moved) {
            libgui_pointer_draw();
            libgui_frame_pace_end(&g_frame_pace, pit_get_ticks(), 0U);
            return;
        }
        if (has_damage) {
            active = count_active_ui_components();
            libgui_frame_pace_set_active_components(&g_frame_pace, active);
            libgui_frame_pace_begin(&g_frame_pace, pit_get_ticks());
            gui_desktop_flush_budgeted(g_frame_pace.frame_start_tick, g_frame_pace.frame_budget_ticks, active);
            libgui_frame_pace_end(&g_frame_pace, pit_get_ticks(),
                                  damage_is_full() ? 1U : (uint32_t)damage_rect_count());
        }
    }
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
    libgui_fill_set_occlude(paint_span_unoccluded);
    libgui_pointer_set_release_hook(input_release_active_action);
    libgui_pointer_set_dirty_hook(desktop_pointer_mark_dirty);
    libgui_pointer_set_present_hook(gui_desktop_present_damage);
    libgui_frame_pace_init(&g_frame_pace, (uint64_t)pit_get_frequency(), 60ULL);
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
        libgui_desktop_set_palette(&desktop_layer, col_desktop(), col_line(), col_accent());
        sync_terminal_viewport_preserve_text();
        desktop_mark_dock_dirty();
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
        int32_t aw = 340;
        int32_t ah = 190;
        int32_t ax;
        int32_t ay;
        int32_t bar_h = (int32_t)DESKTOP_BAR_H;
        struct gui_window *w;
        if (about_id != 0xFFFFFFFFU && window_slot_active((int32_t)about_id)) {
            w = window_slot_active((int32_t)about_id);
            if (w) {
                mark_window_with_border_dirty(w);
                mark_overlapping_windows_dirty((int32_t)about_id);
            }
            (void)gui_window_close(about_id);
            about_id = 0xFFFFFFFFU;
            desktop_mark_dock_dirty();
            gui_desktop_present_damage();
            return 0;
        }
        ax = ((int32_t)fb.width - aw) / 2;
        ay = bar_h + 24;
        if (ax < 8) {
            ax = 8;
        }
        if (ay < bar_h + 4) {
            ay = bar_h + 4;
        }
        if (widget_window_open((uint64_t)ax, (uint64_t)ay, (uint64_t)aw, (uint64_t)ah) == 0) {
            about_id = focus_id;
            (void)widget_focus_set(about_id);
            (void)widget_raise(about_id);
            w = window_slot_active((int32_t)about_id);
            if (w) {
                mark_window_with_border_dirty(w);
                mark_overlapping_windows_dirty((int32_t)about_id);
            }
            desktop_mark_dock_dirty();
        }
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
    if (!desktop_on) {
        return;
    }
    now = pit_get_ticks();
    gui_desktop_tick_periodic(now);
    gui_desktop_frame_step(now, (uint64_t)pit_get_frequency());
}
