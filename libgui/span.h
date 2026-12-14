#ifndef LIBGUI_SPAN_H
#define LIBGUI_SPAN_H

#include <stdint.h>
#include "rect.h"

typedef struct {
    int32_t x;
    int32_t y;
    int32_t w;
    int32_t h;
    uint32_t color;
} libgui_span_cmd_t;

typedef void (*libgui_span_sink_fn)(const libgui_span_cmd_t *cmd, void *user_ctx);

void libgui_span_emit(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color, libgui_span_sink_fn sink,
                      void *user_ctx);
void libgui_span_fill_clipped(int32_t rx, int32_t ry, int32_t rw, int32_t rh, int32_t dx, int32_t dy, int32_t dw,
                              int32_t dh, uint32_t color);
int libgui_span_clip_rect(libgui_rect_t src, libgui_rect_t clip, libgui_rect_t *out);

#endif
