#ifndef CORE_GUI_PAINT_H
#define CORE_GUI_PAINT_H

#include <stdint.h>
#include "surface.h"

typedef struct {
    int32_t x;
    int32_t y;
    int32_t w;
    int32_t h;
} ui_rect_t;

typedef struct {
    int32_t win_id;
    uint32_t z;
} ui_z_node_t;

int32_t paint_clamp_i32(int32_t v, int32_t lo, int32_t hi);
int ui_rect_overlap(ui_rect_t a, ui_rect_t b);
void paint_span_filtered(int32_t win_id, int32_t rx, int32_t ry, int32_t rw, int32_t rh, ui_rect_t clip,
                         uint32_t color);
void paint_span_unoccluded(int32_t win_id, int32_t rx, int32_t ry, int32_t rw, int32_t rh, int32_t dx, int32_t dy,
                           int32_t dw, int32_t dh, uint32_t color);
void paint_scene_damage_front_to_back(int32_t dx, int32_t dy, int32_t dw, int32_t dh, int32_t force_full);
void paint_layer_region_front_priority(span_box_t region, int32_t layer_owner_win_id, uint32_t fill_color);
void paint_damage_span_ex(int32_t dx, int32_t dy, int32_t dw, int32_t dh, int32_t force_full);
void paint_damage_span(int32_t dx, int32_t dy, int32_t dw, int32_t dh);
void draw_str_clipped(int32_t x, int32_t y, const char *text, uint32_t fg, uint32_t bg, int32_t cx, int32_t cy,
                      int32_t cw, int32_t ch);
int point_occluded_by_higher_window(int32_t win_id, int32_t px, int32_t py);
int box_intersects_top_occluder(int32_t win_id, int32_t x0, int32_t y0, int32_t x1, int32_t y1);

#endif
