#ifndef LIBGUI_FRAME_PACE_H
#define LIBGUI_FRAME_PACE_H

#include <stdint.h>

typedef struct {
    uint64_t target_fps;
    uint64_t pit_hz;
    uint64_t base_period_ticks;
    uint64_t rem_numerator;
    uint64_t rem_accum;
    uint64_t frame_period_ticks;
    uint64_t last_frame_tick;
    uint64_t frame_start_tick;
    uint64_t frame_budget_ticks;
    uint32_t active_components;
    uint32_t completed_frames;
    uint32_t overrun_frames;
    uint32_t deferred_rects;
    uint32_t initialized;
} libgui_frame_pace_t;

void libgui_frame_pace_init(libgui_frame_pace_t *pace, uint64_t pit_hz, uint64_t fps);
void libgui_frame_pace_set_fps(libgui_frame_pace_t *pace, uint64_t pit_hz, uint64_t fps);
void libgui_frame_pace_set_active_components(libgui_frame_pace_t *pace, uint32_t active_count);
int libgui_frame_pace_due(const libgui_frame_pace_t *pace, uint64_t now_tick);
void libgui_frame_pace_begin(libgui_frame_pace_t *pace, uint64_t now_tick);
int libgui_frame_pace_within_budget(const libgui_frame_pace_t *pace, uint64_t now_tick, uint32_t work_units_done);
void libgui_frame_pace_end(libgui_frame_pace_t *pace, uint64_t end_tick, uint32_t remaining_rects);
uint64_t libgui_frame_pace_component_budget(uint64_t base_period_ticks, uint32_t active_components);

#endif
