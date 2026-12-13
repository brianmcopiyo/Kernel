#ifndef CORE_GUI_WIDGET_INTERNAL_H
#define CORE_GUI_WIDGET_INTERNAL_H

#include "widget.h"
#include "surface.h"
#include "theme.h"
#include "../textmetric.h"
#include "../smp.h"
#include "../../drivers/gpu/font.h"

extern spinlock_t gpu_lock;

struct gui_window {
    uint32_t used;
    uint32_t focused;
    uint32_t minimized;
    uint32_t maximized;
    uint32_t z;
    uint64_t x;
    uint64_t y;
    uint64_t w;
    uint64_t h;
    uint64_t rest_x;
    uint64_t rest_y;
    uint64_t rest_w;
    uint64_t rest_h;
};

extern struct gui_window windows[GUI_WINDOW_MAX];
extern uint32_t window_count;
extern uint32_t focus_id;
extern uint32_t z_top;

uint64_t snap_axis(uint64_t value, uint64_t step);
uint64_t window_height(const struct gui_window *win);

#endif
