#ifndef ARCH_32BIT_GUI_H
#define ARCH_32BIT_GUI_H

#include <stdint.h>
#include "width.h"

#define GUI32_CLIP_DEPTH 4U
#define GUI32_DIRTY_MAX 8U
#define GUI32_WINDOW_MAX 4U
#define GUI32_TITLE_PX 26U
#define GUI32_STATUS_PX 14U
#define GUI32_BORDER_PX 1U
#define GUI32_CHROME_PX 10U
#define GUI32_CURSOR_W 8U
#define GUI32_CURSOR_H 8U
#define GUI32_CURSOR_CELLS 64U

#define GUI32_STATUS_OK 0U
#define GUI32_STATUS_RANGE 1U
#define GUI32_STATUS_CLIP 2U
#define GUI32_STATUS_FULL 3U

#define GUI32_THEME_DARK 0U
#define GUI32_THEME_LIGHT 1U
#define GUI32_THEME_HIGH 2U

#define UI32_HIT_NONE 0U
#define UI32_HIT_TITLE 1U
#define UI32_HIT_CLIENT 2U
#define UI32_HIT_CLOSE 3U
#define UI32_HIT_MINIMIZE 4U
#define UI32_HIT_MAXIMIZE 5U
#define UI32_HIT_RESIZE 6U

#define UI32_BTN_NORMAL 0U
#define UI32_BTN_HOVER 1U
#define UI32_BTN_ACTIVE 2U
#define UI32_BTN_FOCUS 3U
#define UI32_BTN_DISABLED 4U

#define UI32_SCROLL_VERT 0U
#define UI32_SCROLL_HORIZ 1U

#define GUI32_COLOR_FRAME 0x003A4558U
#define GUI32_COLOR_TITLE 0x00243044U
#define GUI32_COLOR_CLIENT 0x001A2028U
#define GUI32_COLOR_ACCENT 0x00D69922U
#define GUI32_COLOR_STATUS 0x00141820U
#define GUI32_COLOR_METER 0x007EE787U
#define GUI32_COLOR_TEXT 0x00E6EDF3U
#define GUI32_COLOR_BUTTON 0x00303A48U
#define GUI32_COLOR_HOVER 0x004A5870U
#define GUI32_COLOR_ACTIVE 0x00D69922U

struct gui32_rect {
    uint32_t x;
    uint32_t y;
    uint32_t w;
    uint32_t h;
};

struct gui32_window {
    uint32_t used;
    uint32_t focused;
    uint32_t minimized;
    uint32_t maximized;
    uint32_t z;
    uint32_t x;
    uint32_t y;
    uint32_t w;
    uint32_t h;
    uint32_t rest_x;
    uint32_t rest_y;
    uint32_t rest_w;
    uint32_t rest_h;
};

struct gui32_palette {
    uint32_t frame;
    uint32_t title;
    uint32_t client;
    uint32_t accent;
    uint32_t status;
    uint32_t meter;
    uint32_t text;
    uint32_t button;
    uint32_t hover;
    uint32_t active;
};

void gui32_init(void);
uint32_t gui32_status(void);
uint32_t gui32_dirty_count(void);
uint32_t gui32_clip_depth(void);
uint32_t gui32_paints(void);
uint32_t gui32_frames(void);
uint32_t gui32_theme(void);
int gui32_pixel_ok(uint32_t x, uint32_t y);
uint32_t gui32_pixel_offset(uint32_t x, uint32_t y);
int gui32_clip_push(uint32_t x, uint32_t y, uint32_t w, uint32_t h);
int gui32_clip_pop(void);
int gui32_dirty_mark(uint32_t x, uint32_t y, uint32_t w, uint32_t h);
int damage_add_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h);
int damage_add_span(uint32_t x, uint32_t y, uint32_t w);
void damage_clear(void);
void damage_begin(void);
void damage_end(void);
int gui32_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
int gui32_border(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
int gui32_frame(uint32_t x, uint32_t y, uint32_t w, uint32_t h);
int gui32_blit_rect(uint32_t dx, uint32_t dy, uint32_t sx, uint32_t sy, uint32_t w, uint32_t h);
int gui32_set_theme(uint32_t theme);
int gui32_cursor_set(uint32_t x, uint32_t y);
int gui32_cursor_move(uint32_t x, uint32_t y);
int gui32_cursor_hide(void);
uint32_t gui32_cursor_x(void);
uint32_t gui32_cursor_y(void);
uint32_t gui32_cursor_visible(void);
int gui32_flush(void);
const struct gui32_palette *ui32_palette(void);
uint32_t ui32_window_count(void);
uint32_t ui32_focus(void);
int ui32_window_open(uint32_t x, uint32_t y, uint32_t w, uint32_t h);
int ui32_window_focus(uint32_t id);
int ui32_raise(uint32_t id);
int ui32_cycle_focus(void);
uint32_t ui32_hit_test(uint32_t x, uint32_t y, uint32_t *out_id);
int ui32_window_move(uint32_t id, uint32_t x, uint32_t y);
int ui32_window_resize(uint32_t id, uint32_t w, uint32_t h);
int ui32_window_minimize(uint32_t id);
int ui32_window_close(uint32_t id);
int ui32_panel_draw(uint32_t id);
int ui32_meter(uint32_t id, uint32_t percent);
int ui32_button(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t state);
int ui32_label(uint32_t x, uint32_t y);
int ui32_divider(uint32_t x, uint32_t y, uint32_t length, uint32_t vertical);
int ui32_scrollbar(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t orient, uint32_t value, uint32_t maximum);
int gui32_desktop_present(void);
int gui32_self_test(void);

#endif
