#ifndef LIBGUI_TASKBAR_H
#define LIBGUI_TASKBAR_H

#include <stdint.h>

enum {
    LIBGUI_TASKBAR_HIT_NONE = 0,
    LIBGUI_TASKBAR_HIT_TERM = 1,
    LIBGUI_TASKBAR_HIT_SYSMON = 2,
    LIBGUI_TASKBAR_HIT_ABOUT = 3,
    LIBGUI_TASKBAR_HIT_THEME = 4,
    LIBGUI_TASKBAR_HIT_BAR = 5
};

typedef struct {
    int32_t x;
    int32_t y;
    int32_t w;
    int32_t h;
} libgui_pill_t;

typedef struct {
    int32_t x;
    int32_t y;
    int32_t w;
    int32_t h;
    uint32_t bg_color;
    uint32_t border_color;
    uint32_t active_color;
    uint32_t inactive_color;
    uint32_t text_color;
    libgui_pill_t term_box;
    libgui_pill_t sysmon_box;
    libgui_pill_t about_box;
    libgui_pill_t theme_box;
} libgui_taskbar_t;

void libgui_taskbar_layout(libgui_taskbar_t *bar, int32_t screen_w, int32_t screen_h, int32_t bar_h, int32_t margin_x,
                           int32_t margin_bottom);
void libgui_taskbar_set_palette(libgui_taskbar_t *bar, uint32_t bg, uint32_t border, uint32_t active, uint32_t inactive,
                                uint32_t text);
void libgui_taskbar_store_theme_colors(uint32_t bg, uint32_t border, uint32_t active, uint32_t inactive, uint32_t text);
void libgui_taskbar_set_occlude(int enable);
void libgui_taskbar_paint_chrome(const libgui_taskbar_t *bar, int32_t dx, int32_t dy, int32_t dw, int32_t dh);
void libgui_taskbar_paint_damaged(const libgui_taskbar_t *bar, int32_t dx, int32_t dy, int32_t dw, int32_t dh,
                                  int32_t active_slot);
int libgui_taskbar_hit(const libgui_taskbar_t *bar, int32_t px, int32_t py);

#endif
