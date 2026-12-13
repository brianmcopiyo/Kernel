#ifndef ARCH_32BIT_GUI_H
#define ARCH_32BIT_GUI_H

#include <stdint.h>
#include "width.h"

#define GUI32_CLIP_DEPTH 4U
#define GUI32_DIRTY_MAX 8U
#define GUI32_WINDOW_MAX 4U
#define GUI32_TITLE_PX 14U
#define GUI32_STATUS_PX 14U
#define GUI32_BORDER_PX 1U

#define GUI32_STATUS_OK 0U
#define GUI32_STATUS_RANGE 1U
#define GUI32_STATUS_CLIP 2U
#define GUI32_STATUS_FULL 3U

#define GUI32_COLOR_FRAME 0x003A4558U
#define GUI32_COLOR_TITLE 0x00243044U
#define GUI32_COLOR_CLIENT 0x001A2028U
#define GUI32_COLOR_ACCENT 0x00D69922U
#define GUI32_COLOR_STATUS 0x00141820U
#define GUI32_COLOR_METER 0x007EE787U

struct gui32_rect {
    uint32_t x;
    uint32_t y;
    uint32_t w;
    uint32_t h;
};

struct gui32_window {
    uint32_t used;
    uint32_t focused;
    uint32_t x;
    uint32_t y;
    uint32_t w;
    uint32_t h;
};

void gui32_init(void);
uint32_t gui32_status(void);
uint32_t gui32_dirty_count(void);
uint32_t gui32_clip_depth(void);
uint32_t gui32_paints(void);
uint32_t gui32_frames(void);
int gui32_pixel_ok(uint32_t x, uint32_t y);
uint32_t gui32_pixel_offset(uint32_t x, uint32_t y);
int gui32_clip_push(uint32_t x, uint32_t y, uint32_t w, uint32_t h);
int gui32_clip_pop(void);
int gui32_dirty_mark(uint32_t x, uint32_t y, uint32_t w, uint32_t h);
int gui32_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
int gui32_border(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
int gui32_frame(uint32_t x, uint32_t y, uint32_t w, uint32_t h);
int gui32_flush(void);
uint32_t ui32_window_count(void);
uint32_t ui32_focus(void);
int ui32_window_open(uint32_t x, uint32_t y, uint32_t w, uint32_t h);
int ui32_window_focus(uint32_t id);
int ui32_panel_draw(uint32_t id);
int ui32_meter(uint32_t id, uint32_t percent);
int gui32_self_test(void);

#endif
