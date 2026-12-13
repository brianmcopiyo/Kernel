#ifndef CORE_GUI_H
#define CORE_GUI_H

#include <stdint.h>

#define GUI_STATUS_OK 0U
#define GUI_STATUS_RANGE 1U
#define GUI_STATUS_CLIP 2U
#define GUI_STATUS_FULL 3U

#define GUI_THEME_DARK 0U
#define GUI_THEME_LIGHT 1U
#define GUI_THEME_HIGH 2U

#define GUI_HIT_NONE 0U
#define GUI_HIT_TITLE 1U
#define GUI_HIT_CLIENT 2U
#define GUI_HIT_CLOSE 3U
#define GUI_HIT_MINIMIZE 4U
#define GUI_HIT_MAXIMIZE 5U
#define GUI_HIT_RESIZE 6U

#define GUI_BTN_NORMAL 0U
#define GUI_BTN_HOVER 1U
#define GUI_BTN_ACTIVE 2U
#define GUI_BTN_FOCUS 3U
#define GUI_BTN_DISABLED 4U

#define GUI_SCROLL_VERT 0U
#define GUI_SCROLL_HORIZ 1U
#define GUI_SPLIT_HORIZ 0U
#define GUI_SPLIT_VERT 1U

#define GUI_COLOR_FRAME 0x003A4558U
#define GUI_COLOR_TITLE 0x00243044U
#define GUI_COLOR_CLIENT 0x001A2028U
#define GUI_COLOR_ACCENT 0x00D69922U
#define GUI_COLOR_STATUS 0x00141820U
#define GUI_COLOR_METER 0x007EE787U
#define GUI_COLOR_TEXT 0x00E6EDF3U
#define GUI_COLOR_BUTTON 0x00303A48U
#define GUI_COLOR_HOVER 0x004A5870U
#define GUI_COLOR_ACTIVE 0x00D69922U

struct gui_palette {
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

void gui_init(void);
uint32_t gui_status(void);
uint32_t gui_paints(void);
uint32_t compositor_dirty_count(void);
uint32_t compositor_clip_depth(void);
uint32_t compositor_frames(void);
int compositor_clip_push(uint64_t x, uint64_t y, uint64_t w, uint64_t h);
int compositor_clip_pop(void);
int compositor_invalidate(uint64_t x, uint64_t y, uint64_t w, uint64_t h);
int damage_add_rect(uint64_t x, uint64_t y, uint64_t w, uint64_t h);
int damage_add_span(uint64_t x, uint64_t y, uint64_t w);
void damage_clear(void);
void damage_begin(void);
void damage_end(void);
int damage_clip_active(void);
uint32_t damage_overflow(void);
int damage_intersects(uint64_t x, uint64_t y, uint64_t w, uint64_t h);
int32_t damage_rect_count(void);
int32_t damage_is_full(void);
int damage_get_rect(int32_t index, int32_t *dx, int32_t *dy, int32_t *dw, int32_t *dh);
int damage_consume_rect(int32_t index);
int compositor_flush(void);
int compositor_present(void);
int surface_in_bounds(uint64_t x, uint64_t y);
uint64_t surface_pixel_offset(uint64_t x, uint64_t y);
int surface_fill(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint32_t color);
int surface_border(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint32_t color);
int surface_blit(uint64_t dx, uint64_t dy, uint64_t sx, uint64_t sy, uint64_t w, uint64_t h);
uint32_t widget_window_count(void);
uint32_t widget_focus(void);
int widget_window_open(uint64_t x, uint64_t y, uint64_t w, uint64_t h);
int widget_focus_set(uint32_t id);
int widget_panel_draw(uint32_t id);
int widget_meter(uint32_t id, uint32_t percent);
int widget_button(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint32_t state);
int widget_label(uint64_t x, uint64_t y, char glyph);
int widget_divider(uint64_t x, uint64_t y, uint64_t length, uint32_t vertical);
int widget_scrollbar(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint32_t orient, uint32_t value, uint32_t maximum);
int widget_viewport(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint32_t scroll);
int widget_split(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint32_t orient, uint64_t split_at);
int gui_set_theme(uint32_t theme);
uint32_t gui_theme(void);
const struct gui_palette *gui_palette(void);
int gui_cursor_set(uint64_t x, uint64_t y);
int gui_cursor_move(uint64_t x, uint64_t y);
int gui_cursor_hide(void);
uint64_t gui_cursor_x(void);
uint64_t gui_cursor_y(void);
uint32_t gui_cursor_visible(void);
int gui_window_focus(uint32_t id);
int gui_window_raise(uint32_t id);
int gui_window_lower(uint32_t id);
int gui_window_cycle(void);
uint32_t gui_hit_test(uint64_t x, uint64_t y, uint32_t *out_id);
int gui_window_move(uint32_t id, uint64_t x, uint64_t y);
int gui_window_resize(uint32_t id, uint64_t w, uint64_t h);
int gui_window_minimize(uint32_t id);
int gui_window_toggle_max(uint32_t id);
int gui_window_close(uint32_t id);
int widget_window_rect(uint32_t id, uint64_t *x, uint64_t *y, uint64_t *w, uint64_t *h);
int gui_execute_command(const char *line);
int gui_self_test(void);
int gui_desktop_start(void);
int gui_desktop_active(void);
void gui_desktop_present(void);
void gui_desktop_present_damage(void);
void gui_desktop_frame_step(uint64_t now_tick, uint64_t pit_hz);
void gui_desktop_flush_budgeted(uint64_t frame_start_tick, uint64_t frame_budget_ticks, uint32_t active);
void gui_desktop_tick(void);
void gui_desktop_tick_periodic(uint64_t now_tick);
void gui_desktop_tick_scoped(uint64_t now_tick);
void gui_desktop_tick_overlap_safe(uint64_t now_tick);
void gui_desktop_idle_step(void);
void gui_desktop_input_mouse(int32_t x, int32_t y, uint8_t buttons);
int gui_desktop_scancode(uint8_t scancode, uint8_t alt);
int gui_desktop_theme_set(uint32_t theme);
int gui_desktop_open(const char *name);
int gui_desktop_focus(uint32_t id);

#endif
