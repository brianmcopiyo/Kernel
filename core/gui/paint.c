#include "paint_internal.h"

int clip_on;
int32_t clip_x;
int32_t clip_y;
int32_t clip_w;
int32_t clip_h;
int32_t paint_win_ctx = -1;

z_entry_t g_f2b_order[GUI_WINDOW_MAX];
int32_t g_f2b_front_limit;
int g_f2b_active;


uint64_t term_cx;
uint64_t term_cy;
uint64_t term_cw;
uint64_t term_ch;
int term_bound;


void sync_terminal_viewport_preserve_text(void) {
    libgui_form_t form;
    int32_t cx;
    int32_t cy;
    int32_t cw;
    int32_t ch;
    if (widget_fill_form(term_id, &form) != 0 || form.minimized) {
        return;
    }
    libgui_form_client_rect(&form, &cx, &cy, &cw, &ch);
    term_cx = (uint64_t)cx;
    term_cy = (uint64_t)cy;
    term_cw = (uint64_t)cw;
    term_ch = (uint64_t)ch;
    term_bound = 1;
    {
        const ui_palette_bundle_t *b = gui_theme_bundle();
        if (b) {
            console_set_palette(b->term_fg, b->term_bg);
        } else {
            console_set_palette(0xE2E8F0U, 0x0B1220U);
        }
    }
    console_set_viewport((uint64_t)cx, (uint64_t)cy, (uint64_t)cw, (uint64_t)ch);
}

void bind_terminal(void) {
    libgui_form_t form;
    int32_t cx;
    int32_t cy;
    int32_t cw;
    int32_t ch;
    uint32_t bg;
    if (widget_fill_form(term_id, &form) != 0) {
        return;
    }
    bg = col_term();
    paint_window_chrome(term_id, "Terminal", bg);
    if (form.minimized) {
        return;
    }
    libgui_form_client_rect(&form, &cx, &cy, &cw, &ch);
    term_cx = (uint64_t)cx;
    term_cy = (uint64_t)cy;
    term_cw = (uint64_t)cw;
    term_ch = (uint64_t)ch;
    term_bound = 1;
    (void)bg;
    {
        const ui_palette_bundle_t *b = gui_theme_bundle();
        if (b) {
            console_set_palette(b->term_fg, b->term_bg);
        } else {
            console_set_palette(0xE2E8F0U, 0x0B1220U);
        }
    }
    console_set_viewport((uint64_t)cx, (uint64_t)cy, (uint64_t)cw, (uint64_t)ch);
    if (clip_on) {
        console_replay_clipped((uint64_t)clip_x, (uint64_t)clip_y, (uint64_t)clip_w, (uint64_t)clip_h);
    } else {
        console_replay_viewport();
    }
}

void paint_window_chrome_front_priority(int32_t wid, struct gui_window *w, const z_entry_t *order, int32_t idx,
                                               fb_rect_t clip) {
    int32_t prev_ctx;
    (void)order;
    (void)w;
    (void)clip;
    g_f2b_front_limit = idx;
    prev_ctx = paint_win_ctx;
    paint_win_ctx = wid;
    if ((uint32_t)wid == term_id) {
        paint_window_chrome(term_id, "Terminal", col_term());
    } else if ((uint32_t)wid == sys_id) {
        paint_window_chrome(sys_id, "System Monitor", col_panel());
    } else if ((uint32_t)wid == about_id) {
        paint_window_chrome(about_id, "About", col_panel());
    }
    paint_win_ctx = prev_ctx;
}

void paint_terminal_client_front_priority(struct gui_window *w, const z_entry_t *order, int32_t idx,
                                                fb_rect_t clip) {
    libgui_form_t form;
    int32_t cx;
    int32_t cy;
    int32_t cw;
    int32_t ch;
    int32_t prev_ctx;
    (void)order;
    (void)w;
    (void)clip;
    g_f2b_front_limit = idx;
    if (widget_fill_form(term_id, &form) != 0 || form.minimized) {
        return;
    }
    libgui_form_client_rect(&form, &cx, &cy, &cw, &ch);
    term_cx = (uint64_t)cx;
    term_cy = (uint64_t)cy;
    term_cw = (uint64_t)cw;
    term_ch = (uint64_t)ch;
    term_bound = 1;
    {
        const ui_palette_bundle_t *b = gui_theme_bundle();
        if (b) {
            console_set_palette(b->term_fg, b->term_bg);
        } else {
            console_set_palette(0xE2E8F0U, 0x0B1220U);
        }
    }
    console_set_viewport((uint64_t)cx, (uint64_t)cy, (uint64_t)cw, (uint64_t)ch);
    prev_ctx = paint_win_ctx;
    paint_win_ctx = (int32_t)term_id;
    if (clip_on) {
        console_replay_clipped((uint64_t)clip_x, (uint64_t)clip_y, (uint64_t)clip_w, (uint64_t)clip_h);
    } else {
        console_replay_viewport();
    }
    paint_win_ctx = prev_ctx;
}

void paint_window_client_front_priority(int32_t wid, struct gui_window *w, const z_entry_t *order, int32_t idx,
                                              fb_rect_t clip) {
    int32_t prev_ctx;
    (void)order;
    (void)w;
    (void)clip;
    g_f2b_front_limit = idx;
    prev_ctx = paint_win_ctx;
    paint_win_ctx = wid;
    if ((uint32_t)wid == sys_id) {
        paint_sysmon(0ULL, 0ULL);
    } else if ((uint32_t)wid == about_id) {
        paint_about();
    }
    paint_win_ctx = prev_ctx;
}

void paint_top_bar_front_priority(const z_entry_t *order, int32_t win_count, fb_rect_t clip, int32_t force_full) {
    struct framebuffer_info fb = framebuffer_get_info();
    (void)force_full;
    g_f2b_front_limit = win_count;
    if (!span_hits(0, 0, (int32_t)fb.width, (int32_t)DESKTOP_BAR_H, clip.x, clip.y, clip.w, clip.h)) {
        return;
    }
    (void)order;
    paint_top_bar(fb.width);
}

void paint_dock_front_priority(const z_entry_t *order, int32_t win_count, fb_rect_t clip, int32_t force_full) {
    struct framebuffer_info fb = framebuffer_get_info();
    libgui_taskbar_t bar;
    (void)force_full;
    g_f2b_front_limit = win_count;
    desktop_dock_prepare(&bar, (int32_t)fb.width, (int32_t)fb.height);
    if (!span_hits(bar.x, bar.y, bar.w, bar.h, clip.x, clip.y, clip.w, clip.h)) {
        return;
    }
    (void)order;
    paint_dock(fb.width, fb.height);
}

void paint_desktop_front_priority(const z_entry_t *order, int32_t win_count, fb_rect_t clip, int32_t force_full) {
    struct framebuffer_info fb = framebuffer_get_info();
    int32_t sw;
    int32_t sh;
    (void)force_full;
    (void)order;
    if (!fb.ready) {
        return;
    }
    sw = (int32_t)fb.width;
    sh = (int32_t)fb.height;
    g_f2b_front_limit = win_count;
    libgui_desktop_set_palette(&desktop_layer, col_desktop(), rgb(30, 41, 59), col_accent());
    if (wallpaper_rect_obscured((uint64_t)clip.x, (uint64_t)clip.y, (uint64_t)clip.w, (uint64_t)clip.h, (uint64_t)sw,
                                (uint64_t)sh)) {
        return;
    }
    fill_span_front_priority(g_f2b_order, win_count, clip.x, clip.y, clip.w, clip.h, clip, col_desktop());
    {
        int32_t gx;
        int32_t gy;
        for (gx = (clip.x / 32) * 32; gx < clip.x + clip.w; gx += 32) {
            if (gx >= clip.x && gx < clip.x + clip.w) {
                fill_span_front_priority(g_f2b_order, win_count, gx, clip.y, 1, clip.h, clip, rgb(30, 41, 59));
            }
        }
        for (gy = (clip.y / 32) * 32; gy < clip.y + clip.h; gy += 32) {
            if (gy >= clip.y && gy < clip.y + clip.h) {
                fill_span_front_priority(g_f2b_order, win_count, clip.x, gy, clip.w, 1, clip, rgb(30, 41, 59));
            }
        }
    }
    (void)sh;
}

void paint_layer_region_front_priority(span_box_t region, int32_t layer_owner_win_id, uint32_t fill_color) {
    ui_rect_t clip;
    if (region.w <= 0 || region.h <= 0) {
        return;
    }
    clip.x = region.x;
    clip.y = region.y;
    clip.w = region.w;
    clip.h = region.h;
    paint_span_filtered(layer_owner_win_id, region.x, region.y, region.w, region.h, clip, fill_color);
}

void paint_scene_damage_front_to_back(int32_t dx, int32_t dy, int32_t dw, int32_t dh, int32_t force_full) {
    fb_rect_t clip;
    int32_t win_count;
    int32_t idx;
    clip.x = dx;
    clip.y = dy;
    clip.w = dw;
    clip.h = dh;
    win_count = build_front_to_back_order(g_f2b_order, (int32_t)GUI_WINDOW_MAX);
    g_f2b_active = 1;
    for (idx = 0; idx < win_count; idx++) {
        int32_t wid = g_f2b_order[idx].win_id;
        struct gui_window *w = window_slot_active(wid);
        int32_t wh;
        fb_rect_t wrect;
        if (!w || w->minimized) {
            continue;
        }
        wh = window_current_height(w);
        wrect.x = (int32_t)w->x;
        wrect.y = (int32_t)w->y;
        wrect.w = (int32_t)w->w;
        wrect.h = wh;
        if (!ui_rect_overlap(wrect, clip)) {
            continue;
        }
        paint_window_chrome_front_priority(wid, w, g_f2b_order, idx, clip);
        if ((uint32_t)wid == term_id) {
            paint_terminal_client_front_priority(w, g_f2b_order, idx, clip);
        } else {
            paint_window_client_front_priority(wid, w, g_f2b_order, idx, clip);
        }
    }
    paint_desktop_front_priority(g_f2b_order, win_count, clip, force_full);
    paint_top_bar_front_priority(g_f2b_order, win_count, clip, force_full);
    paint_dock_front_priority(g_f2b_order, win_count, clip, force_full);
    g_f2b_active = 0;
    g_f2b_front_limit = 0;
}

void paint_window_occluded(int32_t win_id, int32_t dx, int32_t dy, int32_t dw, int32_t dh) {
    struct gui_window *w = window_slot_active(win_id);
    int32_t prev_ctx;
    (void)dx;
    (void)dy;
    (void)dw;
    (void)dh;
    if (!w) {
        return;
    }
    prev_ctx = paint_win_ctx;
    paint_win_ctx = win_id;
    if ((uint32_t)win_id == term_id) {
        bind_terminal();
    } else if ((uint32_t)win_id == sys_id) {
        paint_sysmon(0ULL, 0ULL);
    } else if ((uint32_t)win_id == about_id) {
        paint_about();
    }
    paint_win_ctx = prev_ctx;
}

void paint_damage_span_ex(int32_t dx, int32_t dy, int32_t dw, int32_t dh, int32_t force_full) {
    struct framebuffer_info fb = framebuffer_get_info();
    if (!fb.ready || dw <= 0 || dh <= 0) {
        return;
    }
    clip_on = 1;
    clip_x = dx;
    clip_y = dy;
    clip_w = dw;
    clip_h = dh;
    paint_scene_damage_front_to_back(dx, dy, dw, dh, force_full);
    clip_on = 0;
}

void paint_damage_span(int32_t dx, int32_t dy, int32_t dw, int32_t dh) {
    paint_damage_span_ex(dx, dy, dw, dh, 0);
}

void layout_windows(uint64_t sw, uint64_t sh) {
    uint64_t term_w;
    uint64_t term_h;
    uint64_t sys_w;
    uint64_t y0 = DESKTOP_BAR_H + 12ULL;
    uint64_t x0 = 16ULL;
    if (sw < 200ULL) {
        sw = 200ULL;
    }
    if (sh < 160ULL) {
        sh = 160ULL;
    }
    term_w = (sw * 2ULL) / 3ULL;
    if (term_w < 180ULL) {
        term_w = sw > 40ULL ? sw - 40ULL : sw;
    }
    if (term_w + 40ULL > sw) {
        term_w = sw > 40ULL ? sw - 40ULL : sw;
    }
    term_h = sh > y0 + DESKTOP_DOCK_H + 48ULL ? sh - y0 - DESKTOP_DOCK_H - 32ULL : 80ULL;
    sys_w = sw > term_w + 48ULL ? sw - term_w - 48ULL : 120ULL;
    widget_reset();
    if (widget_window_open(x0, y0, term_w, term_h) == 0) {
        term_id = 0U;
    }
    if (widget_window_open(x0 + term_w + 12ULL, y0, sys_w, term_h) == 0) {
        sys_id = 1U;
    }
    about_id = 0xFFFFFFFFU;
    (void)widget_focus_set(term_id);
    (void)widget_raise(term_id);
}
