#ifndef LIBGUI_DESKTOP_H
#define LIBGUI_DESKTOP_H

#include <stdint.h>

typedef struct {
    int32_t x;
    int32_t y;
    int32_t w;
    int32_t h;
    uint32_t base_color;
    uint32_t grid_color;
    uint32_t accent_color;
    int32_t grid_step;
    int32_t selected_x;
    int32_t selected_y;
    int32_t has_selection;
} libgui_desktop_t;

void libgui_desktop_init(libgui_desktop_t *desk, int32_t x, int32_t y, int32_t w, int32_t h);
void libgui_desktop_set_palette(libgui_desktop_t *desk, uint32_t base_color, uint32_t grid_color, uint32_t accent_color);
void libgui_desktop_paint_damaged(const libgui_desktop_t *desk, int32_t dx, int32_t dy, int32_t dw, int32_t dh);
int libgui_desktop_hit(libgui_desktop_t *desk, int32_t px, int32_t py);

#endif
