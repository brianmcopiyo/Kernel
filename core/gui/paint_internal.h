#ifndef CORE_GUI_PAINT_INTERNAL_H
#define CORE_GUI_PAINT_INTERNAL_H

#include "desktop_internal.h"
#include "widget_internal.h"
#include "theme.h"
#include "cursor.h"
#include "paint.h"

typedef ui_rect_t fb_rect_t;
typedef ui_z_node_t z_entry_t;
typedef ui_rect_t rect_i32_t;

extern int clip_on;
extern int32_t clip_x;
extern int32_t clip_y;
extern int32_t clip_w;
extern int32_t clip_h;
extern int32_t paint_win_ctx;
extern z_entry_t g_f2b_order[GUI_WINDOW_MAX];
extern int32_t g_f2b_front_limit;
extern int g_f2b_active;
extern uint64_t term_cx;
extern uint64_t term_cy;
extern uint64_t term_cw;
extern uint64_t term_ch;
extern int term_bound;

int32_t ui_min_i32(int32_t a, int32_t b);
int32_t ui_max_i32(int32_t a, int32_t b);
int32_t i32_min_val(int32_t a, int32_t b);
int32_t i32_max_val(int32_t a, int32_t b);
int ui_rect_overlap(ui_rect_t a, ui_rect_t b);
int span_hits(int32_t x, int32_t y, int32_t w, int32_t h, int32_t dx, int32_t dy, int32_t dw, int32_t dh);
int build_front_to_back_order(z_entry_t *out_list, int32_t max_entries);
int pixel_covered_by_painted_fronts(const z_entry_t *order, int32_t front_limit, int32_t px, int32_t py);
int collect_higher_occluders(int32_t win_id, ui_rect_t clip, ui_rect_t *out_occ, int32_t max_occ);
int occ_list_contains(const ui_rect_t *occ, int32_t occ_n, int32_t px, int32_t py);
int pixel_occluded_now(int32_t win_id, int32_t px, int32_t py);
void fill_span_front_priority(const z_entry_t *order, int32_t front_limit, int32_t rx, int32_t ry, int32_t rw,
                              int32_t rh, fb_rect_t clip, uint32_t color);
void paint_rect_for_window(int32_t win_id, int32_t rx, int32_t ry, int32_t rw, int32_t rh, rect_i32_t clip,
                           uint32_t color);
void paint_clipped_fill(int32_t rx, int32_t ry, int32_t rw, int32_t rh, int32_t dx, int32_t dy, int32_t dw, int32_t dh,
                        uint32_t color);
void draw_glyph_occluded(uint64_t x, uint64_t y, char ch, uint32_t fg, uint32_t bg);
void draw_glyph_checked(uint64_t x, uint64_t y, char ch, uint32_t fg, uint32_t bg);
int rect_inside(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint64_t ox, uint64_t oy, uint64_t ow, uint64_t oh);
int wallpaper_rect_obscured(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint64_t sw, uint64_t sh);
int32_t active_focused_dock_slot(void);
void dock_draw_pill_label(ui_rect_t box, ui_rect_t clip, uint32_t fill_col, uint32_t text_col, const char *label);
void dock_render_pill_clean(ui_rect_t box, ui_rect_t clip, uint32_t fill_col, uint32_t border_col, uint32_t text_col,
                            const char *label);
void fill_rect_unoccluded_spans(int32_t win_id, int32_t x, int32_t y, int32_t w, int32_t h, ui_rect_t clip,
                                uint32_t color);
void paint_window_chrome_front_priority(int32_t wid, struct gui_window *w, const z_entry_t *order, int32_t idx,
                                        fb_rect_t clip);
void paint_terminal_client_front_priority(struct gui_window *w, const z_entry_t *order, int32_t idx, fb_rect_t clip);
void paint_window_client_front_priority(int32_t wid, struct gui_window *w, const z_entry_t *order, int32_t idx,
                                        fb_rect_t clip);
void paint_top_bar_front_priority(const z_entry_t *order, int32_t win_count, fb_rect_t clip, int32_t force_full);
void paint_dock_front_priority(const z_entry_t *order, int32_t win_count, fb_rect_t clip, int32_t force_full);
void paint_desktop_front_priority(const z_entry_t *order, int32_t win_count, fb_rect_t clip, int32_t force_full);
void paint_window_occluded(int32_t win_id, int32_t dx, int32_t dy, int32_t dw, int32_t dh);

#endif
