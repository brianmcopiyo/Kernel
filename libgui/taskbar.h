#ifndef LIBGUI_TASKBAR_H
#define LIBGUI_TASKBAR_H

#include <stdint.h>

#define LIBGUI_TASKBAR_NONE 0U
#define LIBGUI_TASKBAR_TERM 1U
#define LIBGUI_TASKBAR_SYS 2U
#define LIBGUI_TASKBAR_THEME 3U

struct libgui_taskbar {
    uint64_t x;
    uint64_t y;
    uint64_t w;
    uint64_t h;
    uint32_t focus_term;
    uint32_t focus_sys;
};

void libgui_taskbar_layout(struct libgui_taskbar *bar, uint64_t screen_w, uint64_t screen_h, uint64_t height);
void libgui_taskbar_paint(const struct libgui_taskbar *bar, uint32_t fill, uint32_t line, uint32_t accent);
uint32_t libgui_taskbar_hit(const struct libgui_taskbar *bar, uint64_t x, uint64_t y);

#endif
