#ifndef CORE_GUI_SURFACE_H
#define CORE_GUI_SURFACE_H

#include "../gui.h"

#define GUI_CLIP_DEPTH 8U
#define GUI_DIRTY_MAX 16U
#define GUI_BORDER_PX 1ULL
#define GUI_TITLE_PX 26ULL
#define GUI_STATUS_PX 14ULL

struct gui_rect {
    uint64_t x;
    uint64_t y;
    uint64_t w;
    uint64_t h;
};

typedef struct {
    int32_t x;
    int32_t y;
    int32_t w;
    int32_t h;
} span_box_t;

void surface_queue_rect_dedup(span_box_t *list, int32_t *count, int32_t *full_flag, int32_t max_items,
                              span_box_t cand, int32_t sw, int32_t sh);

void compositor_reset(void);
void surface_extent(uint64_t *width, uint64_t *height, uint64_t *pitch, uint64_t *bpp);
int surface_intersect(struct gui_rect a, struct gui_rect b, struct gui_rect *out);
struct gui_rect surface_clip_current(void);
void gui_set_status(uint32_t status);
void gui_note_paint(void);
int surface_back_read(uint64_t x, uint64_t y, uint32_t *out);
int surface_back_write(uint64_t x, uint64_t y, uint32_t color);
int surface_damage(uint64_t x, uint64_t y, uint64_t w, uint64_t h);
void surface_mark_dirty(int32_t x, int32_t y, int32_t w, int32_t h);
void surface_mark_full_dirty(void);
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
int damage_get_rect_struct(int32_t index, int32_t *dx, int32_t *dy, int32_t *dw, int32_t *dh);
int damage_consume_rect(int32_t index);
const struct gui_rect *compositor_dirty_at(uint32_t index);

#endif
