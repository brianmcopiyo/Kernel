#ifndef LIBGUI_POINTER_H
#define LIBGUI_POINTER_H

#include <stdint.h>

typedef void (*libgui_pointer_release_fn)(int32_t px, int32_t py);
typedef void (*libgui_pointer_dirty_fn)(int32_t old_x, int32_t old_y, int32_t new_x, int32_t new_y);
typedef void (*libgui_pointer_present_fn)(void);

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
void libgui_pointer_set_release_hook(libgui_pointer_release_fn fn);
void libgui_pointer_set_dirty_hook(libgui_pointer_dirty_fn fn);
void libgui_pointer_set_present_hook(libgui_pointer_present_fn fn);
void pointer_owner_mark_cursor_region(int32_t old_x, int32_t old_y, int32_t new_x, int32_t new_y);
void pointer_owner_set_pos(int32_t nx, int32_t ny, int32_t fb_w, int32_t fb_h);
void pointer_owner_apply_delta(int32_t dx, int32_t dy, int32_t fb_w, int32_t fb_h);
void pointer_owner_update_buttons(uint32_t next_buttons, int32_t px, int32_t py);

#endif
