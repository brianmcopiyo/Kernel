#include "desktop_internal.h"

uint32_t rgb(uint8_t r, uint8_t g, uint8_t b) {
    return framebuffer_pack_rgb(r, g, b);
}

uint32_t col_desktop(void) {
    uint32_t t = gui_theme();
    if (t == GUI_THEME_LIGHT) {
        return rgb(226, 232, 240);
    }
    if (t == GUI_THEME_HIGH) {
        return rgb(0, 0, 0);
    }
    return rgb(15, 23, 42);
}

uint32_t col_panel(void) {
    uint32_t t = gui_theme();
    if (t == GUI_THEME_LIGHT) {
        return rgb(241, 245, 249);
    }
    if (t == GUI_THEME_HIGH) {
        return rgb(17, 24, 39);
    }
    return rgb(17, 24, 39);
}

uint32_t col_term(void) {
    uint32_t t = gui_theme();
    if (t == GUI_THEME_LIGHT) {
        return rgb(248, 250, 252);
    }
    return rgb(11, 18, 32);
}

uint32_t col_text(void) {
    uint32_t t = gui_theme();
    if (t == GUI_THEME_LIGHT) {
        return rgb(15, 23, 42);
    }
    return rgb(226, 232, 240);
}

uint32_t col_muted(void) {
    return rgb(148, 163, 184);
}

uint32_t col_line(void) {
    uint32_t t = gui_theme();
    if (t == GUI_THEME_HIGH) {
        return rgb(250, 204, 21);
    }
    return rgb(51, 65, 85);
}

uint32_t col_accent(void) {
    const struct gui_palette *pal = gui_palette();
    if (pal != 0) {
        return pal->accent;
    }
    return rgb(56, 189, 248);
}

void draw_str(uint64_t x, uint64_t y, const char *text, uint32_t fg, uint32_t bg) {
    uint64_t adv = font_char_advance();
    if (adv == 0ULL) {
        adv = 10ULL;
    }
    if (!text) {
        return;
    }
    while (*text != '\0') {
        font_draw_glyph(x, y, *text, fg, bg);
        x += adv;
        text++;
    }
}

void draw_u64(uint64_t x, uint64_t y, uint64_t value, uint32_t fg, uint32_t bg) {
    char buf[24];
    int n = 0;
    int i;
    uint64_t adv = font_char_advance();
    if (adv == 0ULL) {
        adv = 10ULL;
    }
    if (value == 0ULL) {
        font_draw_glyph(x, y, '0', fg, bg);
        return;
    }
    while (value > 0ULL && n < 20) {
        buf[n++] = (char)('0' + (value % 10ULL));
        value /= 10ULL;
    }
    for (i = n - 1; i >= 0; i--) {
        font_draw_glyph(x, y, buf[i], fg, bg);
        x += adv;
    }
}

void draw_hex64(uint64_t x, uint64_t y, uint64_t value, uint32_t fg, uint32_t bg) {
    static const char hex[] = "0123456789abcdef";
    uint64_t adv = font_char_advance();
    unsigned int shift;
    if (adv == 0ULL) {
        adv = 10ULL;
    }
    font_draw_glyph(x, y, '0', fg, bg);
    x += adv;
    font_draw_glyph(x, y, 'x', fg, bg);
    x += adv;
    for (shift = 60U;; shift -= 4U) {
        font_draw_glyph(x, y, hex[(value >> shift) & 0xFULL], fg, bg);
        x += adv;
        if (shift == 0U) {
            break;
        }
    }
}

const char *theme_name(void) {
    uint32_t t = gui_theme();
    if (t == GUI_THEME_LIGHT) {
        return "Light";
    }
    if (t == GUI_THEME_HIGH) {
        return "Contrast";
    }
    return "Dark";
}

void paint_wallpaper(uint64_t sw, uint64_t sh) {
    uint64_t x;
    uint64_t y;
    uint32_t bg = col_desktop();
    uint32_t grid = rgb(30, 41, 59);
    framebuffer_fill_rect(0ULL, 0ULL, sw, sh, bg);
    for (x = 0ULL; x < sw; x += 32ULL) {
        framebuffer_fill_rect(x, 0ULL, 1ULL, sh, grid);
    }
    for (y = 0ULL; y < sh; y += 32ULL) {
        framebuffer_fill_rect(0ULL, y, sw, 1ULL, grid);
    }
    framebuffer_fill_rect(0ULL, 0ULL, sw, 1ULL, col_line());
    framebuffer_fill_rect(0ULL, sh > 0ULL ? sh - 1ULL : 0ULL, sw, 1ULL, col_line());
    framebuffer_fill_rect(0ULL, 0ULL, 1ULL, sh, col_line());
    framebuffer_fill_rect(sw > 0ULL ? sw - 1ULL : 0ULL, 0ULL, 1ULL, sh, col_line());
}

void paint_top_bar(uint64_t sw) {
    struct pmm_stats stats = pmm_get_stats();
    struct rtc_wall_time wall;
    uint32_t bar = col_panel();
    uint32_t fg = col_text();
    uint32_t muted = col_muted();
    uint64_t right = sw > 220ULL ? sw - 220ULL : 8ULL;
    framebuffer_fill_rect(0ULL, 0ULL, sw, DESKTOP_BAR_H, bar);
    framebuffer_fill_rect(0ULL, DESKTOP_BAR_H - 1ULL, sw, 1ULL, col_line());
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
    uint64_t x;
    uint64_t y;
    uint64_t w;
    uint64_t h;
    uint32_t focused;
    uint32_t title_c;
    uint32_t frame;
    if (widget_window_rect(id, &x, &y, &w, &h) != 0) {
        return;
    }
    focused = (widget_focus() == id) ? 1U : 0U;
    title_c = focused ? rgb(30, 41, 59) : rgb(15, 23, 42);
    if (gui_theme() == GUI_THEME_LIGHT) {
        title_c = focused ? rgb(203, 213, 225) : rgb(226, 232, 240);
    }
    frame = focused ? col_accent() : col_line();
    framebuffer_fill_rect(x, y, w, h, client);
    framebuffer_fill_rect(x, y, w, GUI_TITLE_PX, title_c);
    framebuffer_fill_rect(x, y, w, 1ULL, frame);
    framebuffer_fill_rect(x, y + h - 1ULL, w, 1ULL, frame);
    framebuffer_fill_rect(x, y, 1ULL, h, frame);
    framebuffer_fill_rect(x + w - 1ULL, y, 1ULL, h, frame);
    draw_str(x + 10ULL, y + 8ULL, title, col_text(), title_c);
    framebuffer_fill_rect(x + w - 18ULL, y + 8ULL, 10ULL, 10ULL, rgb(248, 113, 113));
    framebuffer_fill_rect(x + w - 32ULL, y + 8ULL, 10ULL, 10ULL, rgb(250, 204, 21));
    framebuffer_fill_rect(x + w - 46ULL, y + 8ULL, 10ULL, 10ULL, rgb(74, 222, 128));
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
    paint_window_chrome(sys_id, "System Monitor", bg);
    lead = font_line_leading();
    if (lead == 0ULL) {
        lead = 14ULL;
    }
    cx = x + DESKTOP_PAD;
    cy = y + GUI_TITLE_PX + 8ULL;
    stats = pmm_get_stats();
    draw_str(cx, cy, "Architecture  64-bit", col_text(), bg);
    cy += lead;
    draw_str(cx, cy, "Base", col_muted(), bg);
    draw_hex64(cx + 50ULL, cy, variant_kernel_base(), col_text(), bg);
    cy += lead;
    draw_str(cx, cy, "Free pages", col_muted(), bg);
    draw_u64(cx + 100ULL, cy, stats.free_pages, col_text(), bg);
    cy += lead;
    draw_str(cx, cy, "Tasks", col_muted(), bg);
    draw_u64(cx + 60ULL, cy, (uint64_t)sched_runnable_count(), col_text(), bg);
    cy += lead;
    draw_str(cx, cy, "Jobs", col_muted(), bg);
    draw_u64(cx + 50ULL, cy, (uint64_t)job_count(), col_text(), bg);
    cy += lead;
    draw_str(cx, cy, "GPU  Limine Linear FB", col_text(), bg);
    cy += lead + 4ULL;
    if (stats.total_pages == 0ULL) {
        pct = 0U;
    } else if (stats.free_pages >= stats.total_pages) {
        pct = 100U;
    } else {
        pct = (uint32_t)((stats.free_pages * 100ULL) / stats.total_pages);
    }
    framebuffer_fill_rect(cx, cy, w > 32ULL ? w - 32ULL : 8ULL, 8ULL, col_line());
    if (pct > 0U && w > 32ULL) {
        uint64_t fill = ((w - 32ULL) * (uint64_t)pct) / 100ULL;
        framebuffer_fill_rect(cx, cy, fill == 0ULL ? 1ULL : fill, 8ULL, col_accent());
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
    paint_window_chrome(about_id, "About", bg);
    draw_str(x + DESKTOP_PAD, y + GUI_TITLE_PX + 10ULL, "Pixel desktop on Limine FB", col_text(), bg);
}

void paint_dock(uint64_t sw, uint64_t sh) {
    uint64_t dock_w = sw > 80ULL ? sw - 80ULL : sw;
    uint64_t dock_x = sw > dock_w ? (sw - dock_w) / 2ULL : 0ULL;
    uint64_t dock_y = sh > DESKTOP_DOCK_H + 8ULL ? sh - DESKTOP_DOCK_H - 8ULL : 0ULL;
    uint32_t bar = col_panel();
    uint32_t fg = col_text();
    framebuffer_fill_rect(dock_x, dock_y, dock_w, DESKTOP_DOCK_H, bar);
    framebuffer_fill_rect(dock_x, dock_y, dock_w, 1ULL, col_line());
    framebuffer_fill_rect(dock_x, dock_y + DESKTOP_DOCK_H - 1ULL, dock_w, 1ULL, col_line());
    framebuffer_fill_rect(dock_x + 16ULL, dock_y + 8ULL, 88ULL, 20ULL,
                          widget_focus() == term_id ? col_accent() : col_line());
    draw_str(dock_x + 24ULL, dock_y + 12ULL, "Terminal", fg, widget_focus() == term_id ? col_accent() : bar);
    framebuffer_fill_rect(dock_x + 116ULL, dock_y + 8ULL, 120ULL, 20ULL,
                          widget_focus() == sys_id ? col_accent() : col_line());
    draw_str(dock_x + 124ULL, dock_y + 12ULL, "System Monitor", fg, widget_focus() == sys_id ? col_accent() : bar);
    draw_str(dock_x + 250ULL, dock_y + 12ULL, theme_name(), fg, bar);
    draw_str(dock_x + 310ULL, dock_y + 12ULL, "Tab: Focus | F1-F3: Theme | Mouse: Click/Drag", col_muted(), bar);
}

void bind_terminal(void) {
    uint64_t x;
    uint64_t y;
    uint64_t w;
    uint64_t h;
    uint64_t cx;
    uint64_t cy;
    uint64_t cw;
    uint64_t ch;
    uint32_t bg;
    if (widget_window_rect(term_id, &x, &y, &w, &h) != 0) {
        return;
    }
    bg = col_term();
    paint_window_chrome(term_id, "Terminal", bg);
    cx = x + 1ULL + DESKTOP_PAD;
    cy = y + GUI_TITLE_PX + DESKTOP_PAD;
    if (w <= DESKTOP_PAD * 2ULL + 2ULL || h <= GUI_TITLE_PX + DESKTOP_PAD * 2ULL + 2ULL) {
        return;
    }
    cw = w - DESKTOP_PAD * 2ULL - 2ULL;
    ch = h - GUI_TITLE_PX - DESKTOP_PAD * 2ULL - 2ULL;
    framebuffer_fill_rect(cx, cy, cw, ch, bg);
    console_set_palette(0xE2E8F0U, 0x0B1220U);
    console_set_viewport(cx, cy, cw, ch);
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
