#ifndef LIBGUI_RECT_H
#define LIBGUI_RECT_H

#include <stdint.h>

typedef struct {
    int32_t x;
    int32_t y;
    int32_t w;
    int32_t h;
} libgui_rect_t;

int32_t libgui_i32_min(int32_t a, int32_t b);
int32_t libgui_i32_max(int32_t a, int32_t b);
int32_t libgui_i32_clamp(int32_t v, int32_t lo, int32_t hi);
int libgui_rect_overlap(libgui_rect_t a, libgui_rect_t b);
int libgui_rect_contains_point(libgui_rect_t r, int32_t px, int32_t py);
int libgui_rect_intersect(libgui_rect_t a, libgui_rect_t b, libgui_rect_t *out);
libgui_rect_t libgui_rect_clamp_inside(libgui_rect_t box, libgui_rect_t bounds, int32_t pad);

#endif
