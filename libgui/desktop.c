#include "desktop.h"
#include "bridge.h"

static int32_t clip_min_i32(int32_t a, int32_t b) {
    return a < b ? a : b;
}

static int32_t clip_max_i32(int32_t a, int32_t b) {
    return a > b ? a : b;
}

static void desk_span_sink(const surface_span_cmd_t *cmd, void *user_ctx) {
    (void)user_ctx;
    if (!cmd) {
        return;
    }
    (void)libgui_surface_fill((uint64_t)cmd->x, (uint64_t)cmd->y, (uint64_t)cmd->w, (uint64_t)cmd->h, cmd->color);
}

void libgui_desktop_init(libgui_desktop_t *desk, int32_t x, int32_t y, int32_t w, int32_t h) {
    if (!desk) {
        return;
    }
    desk->x = x;
    desk->y = y;
    desk->w = w > 0 ? w : 0;
    desk->h = h > 0 ? h : 0;
    desk->base_color = 0x0f172aU;
    desk->grid_color = 0x1e293bU;
    desk->accent_color = 0x38bdf8U;
    desk->grid_step = 32;
    desk->selected_x = 0;
    desk->selected_y = 0;
    desk->has_selection = 0;
}

void libgui_desktop_set_palette(libgui_desktop_t *desk, uint32_t base_color, uint32_t grid_color, uint32_t accent_color) {
    if (!desk) {
        return;
    }
    desk->base_color = base_color;
    desk->grid_color = grid_color;
    desk->accent_color = accent_color;
}

void libgui_desktop_paint_damaged(const libgui_desktop_t *desk, int32_t dx, int32_t dy, int32_t dw, int32_t dh) {
    int32_t x0;
    int32_t y0;
    int32_t x1;
    int32_t y1;
    int32_t step;
    int32_t gx;
    int32_t gy;
    int32_t gx_start;
    int32_t gy_start;
    if (!desk || desk->w <= 0 || desk->h <= 0 || dw <= 0 || dh <= 0) {
        return;
    }
    x0 = clip_max_i32(desk->x, dx);
    y0 = clip_max_i32(desk->y, dy);
    x1 = clip_min_i32(desk->x + desk->w, dx + dw);
    y1 = clip_min_i32(desk->y + desk->h, dy + dh);
    if (x1 <= x0 || y1 <= y0) {
        return;
    }
    libgui_surface_emit_rect(x0, y0, x1 - x0, y1 - y0, desk->base_color, desk_span_sink, 0);
    step = desk->grid_step > 0 ? desk->grid_step : 32;
    gx_start = desk->x + ((x0 - desk->x) / step) * step;
    for (gx = gx_start; gx < x1; gx += step) {
        if (gx >= x0) {
            libgui_surface_emit_rect(gx, y0, 1, y1 - y0, desk->grid_color, desk_span_sink, 0);
        }
    }
    gy_start = desk->y + ((y0 - desk->y) / step) * step;
    for (gy = gy_start; gy < y1; gy += step) {
        if (gy >= y0) {
            libgui_surface_emit_rect(x0, gy, x1 - x0, 1, desk->grid_color, desk_span_sink, 0);
        }
    }
}

int libgui_desktop_hit(libgui_desktop_t *desk, int32_t px, int32_t py) {
    if (!desk) {
        return 0;
    }
    if (px < desk->x || py < desk->y || px >= desk->x + desk->w || py >= desk->y + desk->h) {
        return 0;
    }
    desk->selected_x = px;
    desk->selected_y = py;
    desk->has_selection = 1;
    return 1;
}
