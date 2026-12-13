#ifndef CORE_GUI_SURFACE_INTERNAL_H
#define CORE_GUI_SURFACE_INTERNAL_H

#include "surface.h"
#include "cursor.h"
#include "../gpu.h"
#include "../smp.h"
#include "../../drivers/gpu/framebuffer.h"
#include "../../drivers/gpu/font.h"
#include "../textmetric.h"

extern spinlock_t gpu_lock;
extern struct gui_rect clip_stack[GUI_CLIP_DEPTH];
extern uint32_t clip_depth;
extern struct gui_rect dirty_list[GUI_DIRTY_MAX];
extern uint32_t dirty_count;
extern uint32_t paint_count;
extern uint32_t frame_count;
extern uint32_t last_status;
extern uint32_t damage_full;
extern uint32_t damage_clip;
extern uint32_t back_pixels[GPU_SW_WIDTH * GPU_SW_HEIGHT];

uint64_t max_u64(uint64_t a, uint64_t b);
uint64_t min_u64(uint64_t a, uint64_t b);
int span_end(uint64_t origin, uint64_t length, uint64_t *out);
struct gui_rect surface_bounds(void);
int rects_tightly_mergeable(struct gui_rect a, struct gui_rect b);
void merge_into(struct gui_rect *dst, struct gui_rect src);
void surface_fill_hit(struct gui_rect hit, uint32_t color);

#endif
