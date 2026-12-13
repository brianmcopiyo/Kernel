#ifndef LIBGUI_TASKBAR_H
#define LIBGUI_TASKBAR_H

#include <stdint.h>

#define LIBGUI_TASKBAR_NONE 0U
#define LIBGUI_TASKBAR_TERM 1U
#define LIBGUI_TASKBAR_SYS 2U
#define LIBGUI_TASKBAR_THEME 3U
#define LIBGUI_TASKBAR_BAR 4U
#define LIBGUI_TASKBAR_HEIGHT 36ULL

struct libgui_taskbar {
    uint64_t x;
    uint64_t y;
    uint64_t w;
    uint64_t h;
    uint64_t pill_term_x;
    uint64_t pill_sys_x;
    uint64_t pill_theme_x;
    uint64_t pill_y;
    uint64_t pill_h;
    uint64_t pill_term_w;
    uint64_t pill_sys_w;
    uint64_t pill_theme_w;
    uint32_t focus_term;
    uint32_t focus_sys;
};

void libgui_taskbar_layout(struct libgui_taskbar *bar, uint64_t screen_w, uint64_t screen_h, uint64_t height);
void libgui_taskbar_paint(const struct libgui_taskbar *bar, uint32_t fill, uint32_t line, uint32_t accent, uint32_t fg,
                          uint32_t muted, const char *theme);
uint32_t libgui_taskbar_hit(const struct libgui_taskbar *bar, uint64_t x, uint64_t y);

#endif
