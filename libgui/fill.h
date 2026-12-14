#ifndef LIBGUI_FILL_H
#define LIBGUI_FILL_H

#include <stdint.h>

typedef void (*libgui_occlude_fill_fn)(int32_t win_id, int32_t rx, int32_t ry, int32_t rw, int32_t rh, int32_t dx,
                                       int32_t dy, int32_t dw, int32_t dh, uint32_t color);

void libgui_fill_set_occlude(libgui_occlude_fill_fn fn);
void libgui_fill_set_win(int32_t win_id);
void libgui_fill_set_occlude_enabled(int enable);
void libgui_fill_clipped(int32_t rx, int32_t ry, int32_t rw, int32_t rh, int32_t dx, int32_t dy, int32_t dw, int32_t dh,
                         uint32_t color);

#endif
