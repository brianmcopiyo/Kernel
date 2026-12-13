#include "frame_pace.h"

static uint64_t pace_clamp_u64(uint64_t val, uint64_t lo, uint64_t hi) {
    if (val < lo) {
        return lo;
    }
    if (val > hi) {
        return hi;
    }
    return val;
}

void libgui_frame_pace_init(libgui_frame_pace_t *pace, uint64_t pit_hz, uint64_t fps) {
    if (!pace) {
        return;
    }
    pace->last_frame_tick = 0;
    pace->frame_start_tick = 0;
    pace->frame_budget_ticks = 0;
    pace->active_components = 1;
    pace->completed_frames = 0;
    pace->overrun_frames = 0;
    pace->deferred_rects = 0;
    libgui_frame_pace_set_fps(pace, pit_hz, fps);
}

void libgui_frame_pace_set_fps(libgui_frame_pace_t *pace, uint64_t pit_hz, uint64_t fps) {
    uint64_t hz;
    uint64_t rate;
    uint64_t period;
    if (!pace) {
        return;
    }
    hz = pit_hz > 0 ? pit_hz : 1000;
    rate = pace_clamp_u64(fps, 15, 120);
    period = hz / rate;
    if (period == 0) {
        period = 1;
    }
    pace->target_fps = rate;
    pace->frame_period_ticks = period;
}

void libgui_frame_pace_set_active_components(libgui_frame_pace_t *pace, uint32_t active_count) {
    if (!pace) {
        return;
    }
    pace->active_components = active_count > 0 ? active_count : 1;
}

int libgui_frame_pace_due(const libgui_frame_pace_t *pace, uint64_t now_tick) {
    if (!pace) {
        return 0;
    }
    if (pace->completed_frames == 0) {
        return 1;
    }
    if (now_tick < pace->last_frame_tick) {
        return 1;
    }
    return (now_tick - pace->last_frame_tick) >= pace->frame_period_ticks ? 1 : 0;
}

void libgui_frame_pace_begin(libgui_frame_pace_t *pace, uint64_t now_tick) {
    uint64_t reserve;
    uint64_t budget;
    uint32_t comps;
    if (!pace) {
        return;
    }
    pace->frame_start_tick = now_tick;
    reserve = pace->frame_period_ticks / 4;
    if (reserve == 0) {
        reserve = 1;
    }
    budget = pace->frame_period_ticks > reserve ? (pace->frame_period_ticks - reserve) : 1;
    comps = pace->active_components > 0 ? pace->active_components : 1;
    if (comps > 16) {
        uint64_t scaled = (budget * 16) / comps;
        budget = scaled > 0 ? scaled : 1;
    }
    pace->frame_budget_ticks = budget;
}

int libgui_frame_pace_within_budget(const libgui_frame_pace_t *pace, uint64_t now_tick, uint32_t work_units_done) {
    uint32_t comps;
    uint32_t max_units;
    if (!pace) {
        return 1;
    }
    comps = pace->active_components > 0 ? pace->active_components : 1;
    max_units = comps * 8;
    if (max_units < 16) {
        max_units = 16;
    }
    if (work_units_done == 0) {
        return 1;
    }
    if (work_units_done >= max_units) {
        return 0;
    }
    if (now_tick >= pace->frame_start_tick && (now_tick - pace->frame_start_tick) >= pace->frame_budget_ticks) {
        return 0;
    }
    return 1;
}

void libgui_frame_pace_end(libgui_frame_pace_t *pace, uint64_t end_tick, uint32_t remaining_rects) {
    if (!pace) {
        return;
    }
    pace->last_frame_tick = end_tick;
    pace->completed_frames += 1;
    pace->deferred_rects = remaining_rects;
    if (end_tick >= pace->frame_start_tick && (end_tick - pace->frame_start_tick) > pace->frame_budget_ticks) {
        pace->overrun_frames += 1;
    }
}
