#include "desktop.h"
#include "rect.h"
#include "span.h"
#include "bridge.h"

static void desk_span_sink(const libgui_span_cmd_t *cmd, void *user_ctx) {
    (void)user_ctx;
    if (cmd == 0) {
        return;
    }
    (void)libgui_surface_fill((uint64_t)cmd->x, (uint64_t)cmd->y, (uint64_t)cmd->w, (uint64_t)cmd->h, cmd->color);
}

void libgui_desktop_init(libgui_desktop_t *desk, int32_t x, int32_t y, int32_t w, int32_t h) {
    if (desk == 0) {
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
    if (desk == 0) {
        return;
    }
    desk->base_color = base_color;
    desk->grid_color = grid_color;
    desk->accent_color = accent_color;
}

void libgui_desktop_paint_damaged(const libgui_desktop_t *desk, int32_t dx, int32_t dy, int32_t dw, int32_t dh) {
    libgui_rect_t desk_r;
    libgui_rect_t clip;
    libgui_rect_t hit;
    int32_t step;
    int32_t gx;
    int32_t gy;
    int32_t gx_start;
    int32_t gy_start;
    if (desk == 0 || desk->w <= 0 || desk->h <= 0 || dw <= 0 || dh <= 0) {
        return;
    }
    desk_r.x = desk->x;
    desk_r.y = desk->y;
    desk_r.w = desk->w;
    desk_r.h = desk->h;
    clip.x = dx;
    clip.y = dy;
    clip.w = dw;
    clip.h = dh;
    if (!libgui_rect_intersect(desk_r, clip, &hit)) {
        return;
    }
    libgui_span_emit(hit.x, hit.y, hit.w, hit.h, desk->base_color, desk_span_sink, 0);
    step = desk->grid_step > 0 ? desk->grid_step : 32;
    gx_start = desk->x + ((hit.x - desk->x) / step) * step;
    for (gx = gx_start; gx < hit.x + hit.w; gx += step) {
        if (gx >= hit.x) {
            libgui_span_emit(gx, hit.y, 1, hit.h, desk->grid_color, desk_span_sink, 0);
        }
    }
    gy_start = desk->y + ((hit.y - desk->y) / step) * step;
    for (gy = gy_start; gy < hit.y + hit.h; gy += step) {
        if (gy >= hit.y) {
            libgui_span_emit(hit.x, gy, hit.w, 1, desk->grid_color, desk_span_sink, 0);
        }
    }
}

int libgui_desktop_hit(libgui_desktop_t *desk, int32_t px, int32_t py) {
    libgui_rect_t r;
    if (desk == 0) {
        return 0;
    }
    r.x = desk->x;
    r.y = desk->y;
    r.w = desk->w;
    r.h = desk->h;
    if (!libgui_rect_contains_point(r, px, py)) {
        return 0;
    }
    desk->selected_x = px;
    desk->selected_y = py;
    desk->has_selection = 1;
    return 1;
}
