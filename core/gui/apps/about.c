#include "about.h"
#include "../paint_internal.h"
#include "../widget.h"
#include "../widget_internal.h"
#include "../../../drivers/gpu/framebuffer.h"

void about_paint_chrome(void) {
    paint_window_chrome(about_id, "About", col_panel());
}

void about_on_closed(void) {
    about_id = 0xFFFFFFFFU;
}

void about_paint(void) {
    uint64_t x;
    uint64_t y;
    uint64_t w;
    uint64_t h;
    uint32_t bg;
    if (widget_window_rect(about_id, &x, &y, &w, &h) != 0) {
        return;
    }
    bg = col_panel();
    if (!g_f2b_active) {
        paint_window_chrome(about_id, "About", bg);
    }
    if (!clip_on || span_hits((int32_t)(x + DESKTOP_PAD), (int32_t)(y + GUI_TITLE_PX + 10ULL), 240, 16, clip_x, clip_y,
                              clip_w, clip_h)) {
        draw_str(x + DESKTOP_PAD, y + GUI_TITLE_PX + 10ULL, "Pixel desktop on Limine FB", col_text(), bg);
    }
    (void)w;
    (void)h;
}

int about_toggle(void) {
    struct framebuffer_info fb = framebuffer_get_info();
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
        about_on_closed();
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
