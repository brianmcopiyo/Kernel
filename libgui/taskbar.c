#include "taskbar.h"
#include "bridge.h"

void libgui_taskbar_layout(struct libgui_taskbar *bar, uint64_t screen_w, uint64_t screen_h, uint64_t height) {
    if (!bar) {
        return;
    }
    bar->w = screen_w > 80ULL ? screen_w - 80ULL : screen_w;
    bar->x = screen_w > bar->w ? (screen_w - bar->w) / 2ULL : 0ULL;
    bar->h = height;
    bar->y = screen_h > height + 8ULL ? screen_h - height - 8ULL : 0ULL;
}

void libgui_taskbar_paint(const struct libgui_taskbar *bar, uint32_t fill, uint32_t line, uint32_t accent) {
    uint32_t term;
    uint32_t sys;
    if (!bar) {
        return;
    }
    if (damage_clip_active() && damage_overflow() == 0U &&
        !damage_intersects(bar->x, bar->y, bar->w, bar->h)) {
        return;
    }
    term = bar->focus_term ? accent : line;
    sys = bar->focus_sys ? accent : line;
    (void)libgui_surface_fill(bar->x, bar->y, bar->w, bar->h, fill);
    (void)libgui_surface_fill(bar->x, bar->y, bar->w, 1ULL, line);
    if (bar->h > 0ULL) {
        (void)libgui_surface_fill(bar->x, bar->y + bar->h - 1ULL, bar->w, 1ULL, line);
    }
    (void)libgui_surface_fill(bar->x + 16ULL, bar->y + 8ULL, 88ULL, 20ULL, term);
    (void)libgui_surface_fill(bar->x + 116ULL, bar->y + 8ULL, 120ULL, 20ULL, sys);
}

uint32_t libgui_taskbar_hit(const struct libgui_taskbar *bar, uint64_t x, uint64_t y) {
    if (!bar || y < bar->y || y >= bar->y + bar->h || x < bar->x || x >= bar->x + bar->w) {
        return LIBGUI_TASKBAR_NONE;
    }
    if (x >= bar->x + 16ULL && x < bar->x + 104ULL) {
        return LIBGUI_TASKBAR_TERM;
    }
    if (x >= bar->x + 116ULL && x < bar->x + 236ULL) {
        return LIBGUI_TASKBAR_SYS;
    }
    if (x >= bar->x + 250ULL && x < bar->x + 300ULL) {
        return LIBGUI_TASKBAR_THEME;
    }
    return LIBGUI_TASKBAR_NONE;
}
