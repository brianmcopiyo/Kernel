#include "paint_internal.h"

void paint_wallpaper(uint64_t sw, uint64_t sh) {
    libgui_desktop_set_palette(&desktop_layer, col_desktop(), rgb(30, 41, 59), col_accent());
    libgui_desktop_paint_damaged(&desktop_layer, 0, 0, (int32_t)sw, (int32_t)sh);
}

void paint_wallpaper_damage(uint64_t sw, uint64_t sh) {
    uint32_t i;
    uint32_t n;
    if (damage_is_full()) {
        paint_wallpaper(sw, sh);
        return;
    }
    n = compositor_dirty_count();
    libgui_desktop_set_palette(&desktop_layer, col_desktop(), rgb(30, 41, 59), col_accent());
    for (i = 0U; i < n; i++) {
        const struct gui_rect *d = compositor_dirty_at(i);
        if (!d) {
            continue;
        }
        if (wallpaper_rect_obscured(d->x, d->y, d->w, d->h, sw, sh)) {
            continue;
        }
        libgui_desktop_paint_damaged(&desktop_layer, (int32_t)d->x, (int32_t)d->y, (int32_t)d->w, (int32_t)d->h);
    }
}

void paint_top_bar(uint64_t sw) {
    struct pmm_stats stats = pmm_get_stats();
    struct rtc_wall_time wall;
    uint32_t bar = col_panel();
    uint32_t fg = col_text();
    uint32_t muted = col_muted();
    uint64_t right = sw > 220ULL ? sw - 220ULL : 8ULL;
    if (clip_on) {
        paint_clipped_fill(0, 0, (int32_t)sw, (int32_t)DESKTOP_BAR_H, clip_x, clip_y, clip_w, clip_h, bar);
        paint_clipped_fill(0, (int32_t)DESKTOP_BAR_H - 1, (int32_t)sw, 1, clip_x, clip_y, clip_w, clip_h, col_line());
    } else {
        (void)libgui_surface_fill(0ULL, 0ULL, sw, DESKTOP_BAR_H, bar);
        (void)libgui_surface_fill(0ULL, DESKTOP_BAR_H - 1ULL, sw, 1ULL, col_line());
    }
    draw_str(10ULL, 8ULL, "Kernel x86_64", fg, bar);
    draw_str(160ULL, 8ULL, theme_name(), col_accent(), bar);
    draw_str(230ULL, 8ULL, "Free pages", muted, bar);
    draw_u64(330ULL, 8ULL, stats.free_pages, fg, bar);
    draw_str(400ULL, 8ULL, "SMP", muted, bar);
    draw_u64(440ULL, 8ULL, (uint64_t)smp_cpu_count(), fg, bar);
    rtc_get_wall(&wall);
    draw_u64(right, 8ULL, (uint64_t)wall.hour, fg, bar);
    draw_str(right + 24ULL, 8ULL, ":", fg, bar);
    draw_u64(right + 34ULL, 8ULL, (uint64_t)wall.minute, fg, bar);
    draw_str(right + 70ULL, 8ULL, "up", muted, bar);
    draw_u64(right + 94ULL, 8ULL, rtc_uptime_seconds(), fg, bar);
}

void paint_window_chrome(uint32_t id, const char *title, uint32_t client) {
    libgui_form_t form;
    uint32_t title_c;
    uint32_t frame;
    int32_t eh;
    if (widget_fill_form(id, &form) != 0) {
        return;
    }
    title_c = form.focused ? rgb(30, 41, 59) : rgb(15, 23, 42);
    if (gui_theme() == GUI_THEME_LIGHT) {
        title_c = form.focused ? rgb(203, 213, 225) : rgb(226, 232, 240);
    }
    frame = form.focused ? col_accent() : col_line();
    form.title_color = title_c;
    form.border_color = frame;
    form.client_color = client;
    eh = form.minimized ? form.title_h + form.border_px * 2 : form.h;
    libgui_form_set_occlude_win((int32_t)id);
    if (clip_on) {
        if (!span_hits(form.x, form.y, form.w, eh, clip_x, clip_y, clip_w, clip_h)) {
            libgui_form_set_occlude_win(-1);
            return;
        }
        libgui_form_paint_damaged(&form, clip_x, clip_y, clip_w, clip_h);
    } else {
        libgui_form_paint_damaged(&form, form.x, form.y, form.w, eh);
    }
    libgui_form_set_occlude_win(-1);
    {
        int32_t b = form.border_px > 0 ? form.border_px : 1;
        int32_t close_x = form.x + form.w - b - 16;
        int32_t max_x = close_x - 14;
        int32_t min_x = max_x - 14;
        int32_t title_x = form.x + 10;
        int32_t title_y = form.y + 8;
        int32_t title_w = min_x - 4 - title_x;
        if (title_w > 0 && (!clip_on || span_hits(title_x, title_y, title_w, 16, clip_x, clip_y, clip_w, clip_h))) {
            draw_str_clipped(title_x, title_y, title, col_text(), title_c, title_x, form.y + 4, title_w, 16);
        }
    }
}

void paint_sysmon(uint64_t sw, uint64_t sh) {
    uint64_t x;
    uint64_t y;
    uint64_t w;
    uint64_t h;
    uint64_t cx;
    uint64_t cy;
    uint64_t lead;
    uint32_t bg;
    struct pmm_stats stats;
    uint32_t pct;
    (void)sw;
    (void)sh;
    if (widget_window_rect(sys_id, &x, &y, &w, &h) != 0) {
        return;
    }
    bg = col_panel();
    if (!g_f2b_active) {
        paint_window_chrome(sys_id, "System Monitor", bg);
    }
    lead = font_line_leading();
    if (lead == 0ULL) {
        lead = 14ULL;
    }
    cx = x + DESKTOP_PAD;
    cy = y + GUI_TITLE_PX + 8ULL;
    stats = pmm_get_stats();
    if (!clip_on || span_hits((int32_t)cx, (int32_t)cy, 220, (int32_t)lead, clip_x, clip_y, clip_w, clip_h)) {
        draw_str(cx, cy, "Architecture  64-bit", col_text(), bg);
    }
    cy += lead;
    if (!clip_on || span_hits((int32_t)cx, (int32_t)cy, 220, (int32_t)lead, clip_x, clip_y, clip_w, clip_h)) {
        draw_str(cx, cy, "Base", col_muted(), bg);
        draw_hex64(cx + 50ULL, cy, variant_kernel_base(), col_text(), bg);
    }
    cy += lead;
    if (!clip_on || span_hits((int32_t)cx, (int32_t)cy, 220, (int32_t)lead, clip_x, clip_y, clip_w, clip_h)) {
        draw_str(cx, cy, "Free pages", col_muted(), bg);
        draw_u64(cx + 100ULL, cy, stats.free_pages, col_text(), bg);
    }
    cy += lead;
    if (!clip_on || span_hits((int32_t)cx, (int32_t)cy, 160, (int32_t)lead, clip_x, clip_y, clip_w, clip_h)) {
        draw_str(cx, cy, "Tasks", col_muted(), bg);
        draw_u64(cx + 60ULL, cy, (uint64_t)sched_runnable_count(), col_text(), bg);
    }
    cy += lead;
    if (!clip_on || span_hits((int32_t)cx, (int32_t)cy, 160, (int32_t)lead, clip_x, clip_y, clip_w, clip_h)) {
        draw_str(cx, cy, "Jobs", col_muted(), bg);
        draw_u64(cx + 50ULL, cy, (uint64_t)job_count(), col_text(), bg);
    }
    cy += lead;
    if (!clip_on || span_hits((int32_t)cx, (int32_t)cy, 220, (int32_t)lead, clip_x, clip_y, clip_w, clip_h)) {
        draw_str(cx, cy, "GPU  Limine Linear FB", col_text(), bg);
    }
    cy += lead + 4ULL;
    if (stats.total_pages == 0ULL) {
        pct = 0U;
    } else if (stats.free_pages >= stats.total_pages) {
        pct = 100U;
    } else {
        pct = (uint32_t)((stats.free_pages * 100ULL) / stats.total_pages);
    }
    if (clip_on) {
        paint_clipped_fill((int32_t)cx, (int32_t)cy, w > 32ULL ? (int32_t)(w - 32ULL) : 8, 8, clip_x, clip_y, clip_w,
                           clip_h, col_line());
    } else {
        (void)libgui_surface_fill(cx, cy, w > 32ULL ? w - 32ULL : 8ULL, 8ULL, col_line());
    }
    if (pct > 0U && w > 32ULL) {
        uint64_t fill = ((w - 32ULL) * (uint64_t)pct) / 100ULL;
        if (clip_on) {
            paint_clipped_fill((int32_t)cx, (int32_t)cy, (int32_t)(fill == 0ULL ? 1ULL : fill), 8, clip_x, clip_y, clip_w,
                               clip_h, col_accent());
        } else {
            (void)libgui_surface_fill(cx, cy, fill == 0ULL ? 1ULL : fill, 8ULL, col_accent());
        }
    }
}

void paint_about(void) {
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

int32_t active_focused_dock_slot(void) {
    int32_t focused_id = -1;
    int32_t best_id = -1;
    uint32_t best_z = 0U;
    int32_t pick;
    int32_t i;
    for (i = 0; i < (int32_t)GUI_WINDOW_MAX; i++) {
        struct gui_window *w = window_slot_active(i);
        if (!w || w->minimized) {
            continue;
        }
        if (w->focused) {
            focused_id = i;
        }
        if (best_id < 0 || w->z > best_z || (w->z == best_z && i < best_id)) {
            best_id = i;
            best_z = w->z;
        }
    }
    pick = focused_id >= 0 ? focused_id : best_id;
    if (pick >= 0 && (uint32_t)pick == term_id) {
        return DESKTOP_DOCK_ITEM_TERM;
    }
    if (pick >= 0 && (uint32_t)pick == sys_id) {
        return DESKTOP_DOCK_ITEM_SYSMON;
    }
    if (pick >= 0 && about_id != 0xFFFFFFFFU && (uint32_t)pick == about_id) {
        return DESKTOP_DOCK_ITEM_ABOUT;
    }
    return -1;
}

void fill_rect_unoccluded_spans(int32_t win_id, int32_t x, int32_t y, int32_t w, int32_t h, ui_rect_t clip,
                                uint32_t color) {
    int32_t x0;
    int32_t y0;
    int32_t x1;
    int32_t y1;
    int32_t py;
    ui_rect_t sub;
    ui_rect_t occ[GUI_WINDOW_MAX];
    int32_t occ_n;
    if (w <= 0 || h <= 0 || clip.w <= 0 || clip.h <= 0) {
        return;
    }
    x0 = ui_max_i32(x, clip.x);
    y0 = ui_max_i32(y, clip.y);
    x1 = ui_min_i32(x + w, clip.x + clip.w);
    y1 = ui_min_i32(y + h, clip.y + clip.h);
    if (x1 <= x0 || y1 <= y0) {
        return;
    }
    if (g_f2b_active && win_id < 0 && g_f2b_front_limit > 0) {
        fill_span_front_priority(g_f2b_order, g_f2b_front_limit, x0, y0, x1 - x0, y1 - y0, clip, color);
        return;
    }
    sub.x = x0;
    sub.y = y0;
    sub.w = x1 - x0;
    sub.h = y1 - y0;
    occ_n = collect_higher_occluders(win_id, sub, occ, (int32_t)GUI_WINDOW_MAX);
    if (occ_n == 0) {
        (void)libgui_surface_fill((uint64_t)x0, (uint64_t)y0, (uint64_t)(x1 - x0), (uint64_t)(y1 - y0), color);
        return;
    }
    for (py = y0; py < y1; py++) {
        int32_t px = x0;
        while (px < x1) {
            int32_t end;
            if (occ_list_contains(occ, occ_n, px, py)) {
                px += 1;
                continue;
            }
            end = px + 1;
            while (end < x1 && !occ_list_contains(occ, occ_n, end, py)) {
                end += 1;
            }
            (void)libgui_surface_fill((uint64_t)px, (uint64_t)py, (uint64_t)(end - px), 1ULL, color);
            px = end;
        }
    }
}

void dock_render_pill_clean(ui_rect_t box, ui_rect_t clip, uint32_t fill_col, uint32_t border_col, uint32_t text_col,
                            const char *label) {
    int32_t len = 0;
    int32_t text_w;
    int32_t tx;
    int32_t ty;
    ui_rect_t pill_clip;
    if (box.w <= 0 || box.h <= 0) {
        return;
    }
    if (!ui_rect_overlap(box, clip)) {
        return;
    }
    pill_clip.x = ui_max_i32(box.x, clip.x);
    pill_clip.y = ui_max_i32(box.y, clip.y);
    pill_clip.w = ui_min_i32(box.x + box.w, clip.x + clip.w) - pill_clip.x;
    pill_clip.h = ui_min_i32(box.y + box.h, clip.y + clip.h) - pill_clip.y;
    if (pill_clip.w <= 0 || pill_clip.h <= 0) {
        return;
    }
    fill_rect_unoccluded_spans(-1, box.x, box.y, box.w, box.h, pill_clip, fill_col);
    if (box.w >= 4 && box.h >= 4) {
        fill_rect_unoccluded_spans(-1, box.x, box.y, box.w, 1, pill_clip, border_col);
        fill_rect_unoccluded_spans(-1, box.x, box.y + box.h - 1, box.w, 1, pill_clip, border_col);
        fill_rect_unoccluded_spans(-1, box.x, box.y, 1, box.h, pill_clip, border_col);
        fill_rect_unoccluded_spans(-1, box.x + box.w - 1, box.y, 1, box.h, pill_clip, border_col);
    }
    while (label && label[len] != '\0') {
        len += 1;
    }
    text_w = len * 8;
    tx = box.x + (box.w - text_w) / 2;
    if (tx < box.x + 6) {
        tx = box.x + 6;
    }
    ty = box.y + (box.h - 8) / 2;
    if (ty < box.y + 1) {
        ty = box.y + 1;
    }
    draw_str_clipped(tx, ty, label, text_col, fill_col, pill_clip.x + 2, pill_clip.y + 1,
                     pill_clip.w > 4 ? pill_clip.w - 4 : 0, pill_clip.h > 2 ? pill_clip.h - 2 : 0);
}

void dock_draw_pill_label(ui_rect_t box, ui_rect_t clip, uint32_t fill_col, uint32_t text_col, const char *label) {
    dock_render_pill_clean(box, clip, fill_col, col_line(), text_col, label);
}

void desktop_dock_prepare(libgui_taskbar_t *bar, int32_t sw, int32_t sh) {
    static const int32_t dock_widths[DESKTOP_DOCK_ITEM_COUNT] = {96, 136, 76, 80};
    if (bar == 0) {
        return;
    }
    libgui_taskbar_layout(bar, sw, sh, (int32_t)DESKTOP_DOCK_H, 40, 8);
    libgui_taskbar_set_items(bar, dock_widths, DESKTOP_DOCK_ITEM_COUNT);
}

void desktop_mark_dock_dirty(void) {
    libgui_taskbar_t bar;
    struct framebuffer_info fb = framebuffer_get_info();
    if (!fb.ready) {
        return;
    }
    desktop_dock_prepare(&bar, (int32_t)fb.width, (int32_t)fb.height);
    surface_mark_dirty(bar.x - 2, bar.y - 2, bar.w + 4, bar.h + 4);
}

void paint_dock(uint64_t sw, uint64_t sh) {
    libgui_taskbar_t bar;
    int32_t slot;
    ui_rect_t clip;
    ui_rect_t term_box;
    ui_rect_t sysmon_box;
    ui_rect_t about_box;
    ui_rect_t theme_box;
    libgui_rect_t box;
    uint32_t fill_term;
    uint32_t fill_sys;
    uint32_t fill_abt;
    uint32_t fill_theme;
    uint32_t border;
    desktop_dock_prepare(&bar, (int32_t)sw, (int32_t)sh);
    libgui_taskbar_set_palette(&bar, col_panel(), col_line(), col_accent(), rgb(30, 41, 59), col_text());
    slot = active_focused_dock_slot();
    if (clip_on) {
        clip.x = clip_x;
        clip.y = clip_y;
        clip.w = clip_w;
        clip.h = clip_h;
    } else {
        clip.x = bar.x;
        clip.y = bar.y;
        clip.w = bar.w;
        clip.h = bar.h;
    }
    libgui_taskbar_set_occlude(1);
    libgui_taskbar_paint_chrome(&bar, clip.x, clip.y, clip.w, clip.h);
    libgui_taskbar_set_occlude(0);
    box = libgui_taskbar_item_box(&bar, DESKTOP_DOCK_ITEM_TERM);
    term_box.x = box.x;
    term_box.y = box.y;
    term_box.w = box.w;
    term_box.h = box.h;
    box = libgui_taskbar_item_box(&bar, DESKTOP_DOCK_ITEM_SYSMON);
    sysmon_box.x = box.x;
    sysmon_box.y = box.y;
    sysmon_box.w = box.w;
    sysmon_box.h = box.h;
    box = libgui_taskbar_item_box(&bar, DESKTOP_DOCK_ITEM_ABOUT);
    about_box.x = box.x;
    about_box.y = box.y;
    about_box.w = box.w;
    about_box.h = box.h;
    box = libgui_taskbar_item_box(&bar, DESKTOP_DOCK_ITEM_THEME);
    theme_box.x = box.x;
    theme_box.y = box.y;
    theme_box.w = box.w;
    theme_box.h = box.h;
    border = col_line();
    {
        const ui_palette_bundle_t *b = gui_theme_bundle();
        uint32_t inactive = b ? b->pill_inactive : rgb(30, 41, 59);
        fill_term = slot == DESKTOP_DOCK_ITEM_TERM ? col_accent() : inactive;
        fill_sys = slot == DESKTOP_DOCK_ITEM_SYSMON ? col_accent() : inactive;
        fill_abt = slot == DESKTOP_DOCK_ITEM_ABOUT ? col_accent() : inactive;
        fill_theme = inactive;
    }
    dock_render_pill_clean(term_box, clip, fill_term, border, col_text(), "Terminal");
    dock_render_pill_clean(sysmon_box, clip, fill_sys, border, col_text(), "System Monitor");
    dock_render_pill_clean(about_box, clip, fill_abt, border, col_text(), "About");
    dock_render_pill_clean(theme_box, clip, fill_theme, border, col_text(), theme_name());
}
