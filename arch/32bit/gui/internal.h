#ifndef ARCH_32BIT_GUI_INTERNAL_H
#define ARCH_32BIT_GUI_INTERNAL_H

#include "../gui.h"
#include "../video.h"
#include "../priv.h"
#include "../../variant.h"
#include "../../../drivers/gpu/framebuffer.h"
#include "../../../drivers/gpu/font.h"
#include "../../../drivers/console/console.h"

extern struct gui32_rect clip_stack[GUI32_CLIP_DEPTH];
extern uint32_t clip_depth;
extern struct gui32_rect dirty_list[GUI32_DIRTY_MAX];
extern uint32_t dirty_count;
extern struct gui32_window windows[GUI32_WINDOW_MAX];
extern uint32_t window_count;
extern uint32_t focus_id;
extern uint32_t paint_count;
extern uint32_t frame_count;
extern uint32_t last_status;
extern uint32_t z_top;
extern uint32_t theme_id;
extern struct gui32_palette palette;
extern uint32_t cursor_px;
extern uint32_t cursor_py;
extern uint32_t saved_px;
extern uint32_t saved_py;
extern uint32_t cursor_on;
extern uint32_t cursor_saved;
extern uint32_t cursor_off[GUI32_CURSOR_CELLS];
extern uint32_t cursor_color[GUI32_CURSOR_CELLS];
extern uint32_t damage_full;
extern uint32_t damage_clip;

uint32_t max_u32(uint32_t a, uint32_t b);
uint32_t min_u32(uint32_t a, uint32_t b);
int rect_end(uint32_t origin, uint32_t length, uint32_t *out);
int intersect_rect(struct gui32_rect a, struct gui32_rect b, struct gui32_rect *out);
struct gui32_rect surface_rect(void);
struct gui32_rect current_clip(void);
int apply_fb_clip(struct gui32_rect r);
int rects_overlap(struct gui32_rect a, struct gui32_rect b);
void merge_into(struct gui32_rect *dst, struct gui32_rect src);
int priv_ok(void);
void apply_theme(uint32_t theme);
int damage_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h);
int damage_add_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h);
int damage_add_span(uint32_t x, uint32_t y, uint32_t w);
void damage_clear(void);
void damage_begin(void);
void damage_end(void);
int rects_mergeable(struct gui32_rect a, struct gui32_rect b);
uint32_t window_height(const struct gui32_window *win);
void restore_cursor(void);
void save_cursor(void);
void draw_cursor(void);
void desktop32_text(uint32_t x, uint32_t y, const char *text, uint32_t fg, uint32_t bg);

#endif
