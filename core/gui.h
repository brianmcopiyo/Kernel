#ifndef CORE_GUI_H
#define CORE_GUI_H

#include <stdint.h>

#define GUI_STATUS_OK 0U
#define GUI_STATUS_RANGE 1U
#define GUI_STATUS_CLIP 2U
#define GUI_STATUS_FULL 3U

#define GUI_COLOR_FRAME 0x003A4558U
#define GUI_COLOR_TITLE 0x00243044U
#define GUI_COLOR_CLIENT 0x001A2028U
#define GUI_COLOR_ACCENT 0x00D69922U
#define GUI_COLOR_STATUS 0x00141820U
#define GUI_COLOR_METER 0x007EE787U
#define GUI_COLOR_TEXT 0x00E6EDF3U

void gui_init(void);
uint32_t gui_status(void);
uint32_t gui_paints(void);
uint32_t compositor_dirty_count(void);
uint32_t compositor_clip_depth(void);
uint32_t compositor_frames(void);
int compositor_clip_push(uint64_t x, uint64_t y, uint64_t w, uint64_t h);
int compositor_clip_pop(void);
int compositor_invalidate(uint64_t x, uint64_t y, uint64_t w, uint64_t h);
int compositor_flush(void);
int surface_in_bounds(uint64_t x, uint64_t y);
uint64_t surface_pixel_offset(uint64_t x, uint64_t y);
int surface_fill(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint32_t color);
int surface_border(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint32_t color);
uint32_t widget_window_count(void);
uint32_t widget_focus(void);
int widget_window_open(uint64_t x, uint64_t y, uint64_t w, uint64_t h);
int widget_focus_set(uint32_t id);
int widget_panel_draw(uint32_t id);
int widget_meter(uint32_t id, uint32_t percent);
int gui_execute_command(const char *line);
int gui_self_test(void);

#endif
