#include "span.h"
#include "bridge.h"

void libgui_span_emit(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color, libgui_span_sink_fn sink,
                      void *user_ctx) {
    libgui_span_cmd_t cmd;
    if (w <= 0 || h <= 0 || sink == 0) {
        return;
    }
    cmd.x = x;
    cmd.y = y;
    cmd.w = w;
    cmd.h = h;
    cmd.color = color;
    sink(&cmd, user_ctx);
}

int libgui_span_clip_rect(libgui_rect_t src, libgui_rect_t clip, libgui_rect_t *out) {
    return libgui_rect_intersect(src, clip, out);
}

static void span_fill_sink(const libgui_span_cmd_t *cmd, void *user_ctx) {
    (void)user_ctx;
    if (cmd == 0) {
        return;
    }
    (void)libgui_surface_fill((uint64_t)cmd->x, (uint64_t)cmd->y, (uint64_t)cmd->w, (uint64_t)cmd->h, cmd->color);
}

void libgui_span_fill_clipped(int32_t rx, int32_t ry, int32_t rw, int32_t rh, int32_t dx, int32_t dy, int32_t dw,
                              int32_t dh, uint32_t color) {
    libgui_rect_t src;
    libgui_rect_t clip;
    libgui_rect_t hit;
    src.x = rx;
    src.y = ry;
    src.w = rw;
    src.h = rh;
    clip.x = dx;
    clip.y = dy;
    clip.w = dw;
    clip.h = dh;
    if (!libgui_rect_intersect(src, clip, &hit)) {
        return;
    }
    libgui_span_emit(hit.x, hit.y, hit.w, hit.h, color, span_fill_sink, 0);
}
