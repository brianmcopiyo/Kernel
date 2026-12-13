#ifndef LIBGUI_DESKTOP_H
#define LIBGUI_DESKTOP_H

#include <stdint.h>

#define LIBGUI_HIT_WALL 0U
#define LIBGUI_HIT_BAR 1U
#define LIBGUI_HIT_DOCK 2U
#define LIBGUI_HIT_CLIENT 3U

void libgui_desktop_paint(uint64_t width, uint64_t height, uint32_t backdrop, uint32_t grid, uint32_t frame);
void libgui_desktop_paint_rect(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint32_t backdrop, uint32_t grid,
                               uint32_t frame);
uint32_t libgui_desktop_hit(uint64_t x, uint64_t y, uint64_t width, uint64_t height, uint64_t bar_h, uint64_t dock_h);

#endif
