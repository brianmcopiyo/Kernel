#ifndef LIBGUI_POINTER_H
#define LIBGUI_POINTER_H

#include <stdint.h>

void libgui_pointer_reset(void);
void libgui_pointer_warp(int32_t x, int32_t y);
void libgui_pointer_bounds(uint64_t width, uint64_t height);
int libgui_pointer_apply_delta(int32_t dx, int32_t dy);
void libgui_pointer_move_delta(int32_t dx, int32_t dy);
void libgui_pointer_nudge(int32_t dx, int32_t dy);
void libgui_pointer_buttons(uint8_t buttons);
void libgui_pointer_set_buttons(uint8_t buttons);
int32_t libgui_pointer_x(void);
int32_t libgui_pointer_y(void);
uint8_t libgui_pointer_buttons_get(void);
void libgui_pointer_pump(void);
void libgui_pointer_draw(void);
void libgui_pointer_invalidate(void);
void libgui_pointer_sync_ps2(void);
int libgui_pointer_needs_redraw(void);

#endif
