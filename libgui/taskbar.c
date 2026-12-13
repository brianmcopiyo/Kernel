#include "taskbar.h"
#include "bridge.h"
#include "../drivers/gpu/font.h"

static void taskbar_text(uint64_t x, uint64_t y, const char *text, uint32_t fg, uint32_t bg) {
    uint64_t adv = font_char_advance();
    uint64_t lead = font_line_leading();
    if (adv == 0ULL) {
        adv = 10ULL;
    }
    if (lead == 0ULL) {
        lead = 14ULL;
    }
    if (!text) {
        return;
    }
    while (*text != '\0') {
        if (!damage_clip_active() || damage_overflow() != 0U || damage_intersects(x, y, adv, lead)) {
            font_draw_glyph(x, y, *text, fg, bg);
        }
        x += adv;
        text++;
    }
}

void libgui_taskbar_layout(struct libgui_taskbar *bar, uint64_t screen_w, uint64_t screen_h, uint64_t height) {
    if (!bar) {
        return;
    }
    bar->h = height == 0ULL ? LIBGUI_TASKBAR_HEIGHT : height;
    bar->w = screen_w > 80ULL ? screen_w - 80ULL : screen_w;
    bar->x = screen_w > bar->w ? (screen_w - bar->w) / 2ULL : 0ULL;
    bar->y = screen_h > bar->h + 8ULL ? screen_h - bar->h - 8ULL : 0ULL;
    bar->pill_y = bar->y + 8ULL;
    bar->pill_h = 20ULL;
    bar->pill_term_x = bar->x + 16ULL;
    bar->pill_term_w = 88ULL;
    bar->pill_sys_x = bar->x + 116ULL;
    bar->pill_sys_w = 120ULL;
    bar->pill_theme_x = bar->x + 250ULL;
    bar->pill_theme_w = 50ULL;
}

void libgui_taskbar_paint(const struct libgui_taskbar *bar, uint32_t fill, uint32_t line, uint32_t accent, uint32_t fg,
                          uint32_t muted, const char *theme) {
    uint32_t term;
    uint32_t sys;
    if (!bar) {
        return;
    }
    if (damage_clip_active() && damage_overflow() == 0U && !damage_intersects(bar->x, bar->y, bar->w, bar->h)) {
        return;
    }
    term = bar->focus_term ? accent : line;
    sys = bar->focus_sys ? accent : line;
    (void)libgui_surface_fill(bar->x, bar->y, bar->w, bar->h, fill);
    (void)libgui_surface_fill(bar->x, bar->y, bar->w, 1ULL, line);
    if (bar->h > 0ULL) {
        (void)libgui_surface_fill(bar->x, bar->y + bar->h - 1ULL, bar->w, 1ULL, line);
    }
    (void)libgui_surface_fill(bar->pill_term_x, bar->pill_y, bar->pill_term_w, bar->pill_h, term);
    (void)libgui_surface_fill(bar->pill_sys_x, bar->pill_y, bar->pill_sys_w, bar->pill_h, sys);
    taskbar_text(bar->pill_term_x + 8ULL, bar->pill_y + 4ULL, "Terminal", fg, term);
    taskbar_text(bar->pill_sys_x + 8ULL, bar->pill_y + 4ULL, "System Monitor", fg, sys);
    taskbar_text(bar->pill_theme_x, bar->pill_y + 4ULL, theme ? theme : "Dark", fg, fill);
    taskbar_text(bar->x + 310ULL, bar->pill_y + 4ULL, "Tab: Focus | F1-F3: Theme | Mouse: Click/Drag", muted, fill);
}

uint32_t libgui_taskbar_hit(const struct libgui_taskbar *bar, uint64_t x, uint64_t y) {
    if (!bar || y < bar->y || y >= bar->y + bar->h || x < bar->x || x >= bar->x + bar->w) {
        return LIBGUI_TASKBAR_NONE;
    }
    if (x >= bar->pill_term_x && x < bar->pill_term_x + bar->pill_term_w) {
        return LIBGUI_TASKBAR_TERM;
    }
    if (x >= bar->pill_sys_x && x < bar->pill_sys_x + bar->pill_sys_w) {
        return LIBGUI_TASKBAR_SYS;
    }
    if (x >= bar->pill_theme_x && x < bar->pill_theme_x + bar->pill_theme_w) {
        return LIBGUI_TASKBAR_THEME;
    }
    return LIBGUI_TASKBAR_BAR;
}
