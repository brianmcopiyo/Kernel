#ifndef LIBGUI_BUTTON_H
#define LIBGUI_BUTTON_H

#include <stdint.h>
#include "rect.h"

typedef struct {
    libgui_rect_t box;
    uint32_t fill_color;
    uint32_t border_color;
    int32_t active;
} libgui_button_t;

int libgui_button_hit(const libgui_button_t *btn, int32_t px, int32_t py);
void libgui_button_paint(const libgui_button_t *btn, int32_t dx, int32_t dy, int32_t dw, int32_t dh);
libgui_rect_t libgui_button_layout_next(int32_t *cursor_x, int32_t y, int32_t width, int32_t height, int32_t gap,
                                        libgui_rect_t bar_bounds, int32_t pad);

#endif
