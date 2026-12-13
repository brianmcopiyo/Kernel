#include "desktop.h"
#include "bridge.h"

void libgui_desktop_paint(uint64_t width, uint64_t height, uint32_t backdrop, uint32_t grid, uint32_t frame) {
    uint64_t x;
    uint64_t y;
    (void)libgui_surface_fill(0ULL, 0ULL, width, height, backdrop);
    for (x = 0ULL; x < width; x += 32ULL) {
        if (!damage_clip_active() || damage_overflow() != 0U || damage_intersects(x, 0ULL, 1ULL, height)) {
            (void)libgui_surface_fill(x, 0ULL, 1ULL, height, grid);
        }
    }
    for (y = 0ULL; y < height; y += 32ULL) {
        if (!damage_clip_active() || damage_overflow() != 0U || damage_intersects(0ULL, y, width, 1ULL)) {
            (void)libgui_surface_fill(0ULL, y, width, 1ULL, grid);
        }
    }
    (void)libgui_surface_fill(0ULL, 0ULL, width, 1ULL, frame);
    if (height > 0ULL) {
        (void)libgui_surface_fill(0ULL, height - 1ULL, width, 1ULL, frame);
    }
    (void)libgui_surface_fill(0ULL, 0ULL, 1ULL, height, frame);
    if (width > 0ULL) {
        (void)libgui_surface_fill(width - 1ULL, 0ULL, 1ULL, height, frame);
    }
}

uint32_t libgui_desktop_hit(uint64_t x, uint64_t y, uint64_t width, uint64_t height, uint64_t bar_h, uint64_t dock_h) {
    uint64_t dock_y;
    (void)width;
    if (y < bar_h) {
        return LIBGUI_HIT_BAR;
    }
    dock_y = height > dock_h + 8ULL ? height - dock_h - 8ULL : 0ULL;
    if (y >= dock_y) {
        return LIBGUI_HIT_DOCK;
    }
    (void)x;
    return LIBGUI_HIT_CLIENT;
}
