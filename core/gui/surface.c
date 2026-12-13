#include "surface_internal.h"

extern spinlock_t gpu_lock;

struct gui_rect clip_stack[GUI_CLIP_DEPTH];
uint32_t clip_depth;
struct gui_rect dirty_list[GUI_DIRTY_MAX];
uint32_t dirty_count;
uint32_t paint_count;
uint32_t frame_count;
uint32_t last_status;
uint32_t damage_full;
uint32_t damage_clip;
uint32_t back_pixels[GPU_SW_WIDTH * GPU_SW_HEIGHT];

uint64_t max_u64(uint64_t a, uint64_t b) {
    return a > b ? a : b;
}

uint64_t min_u64(uint64_t a, uint64_t b) {
    return a < b ? a : b;
}

int span_end(uint64_t origin, uint64_t length, uint64_t *out) {
    if (length == 0ULL || out == 0) {
        return 0;
    }
    if (origin > (~0ULL - length)) {
        return 0;
    }
    *out = origin + length;
    return 1;
}

int surface_intersect(struct gui_rect a, struct gui_rect b, struct gui_rect *out) {
    uint64_t ax1;
    uint64_t ay1;
    uint64_t bx1;
    uint64_t by1;
    uint64_t x0;
    uint64_t y0;
    uint64_t x1;
    uint64_t y1;
    if (!out || !span_end(a.x, a.w, &ax1) || !span_end(a.y, a.h, &ay1) ||
        !span_end(b.x, b.w, &bx1) || !span_end(b.y, b.h, &by1)) {
        return 0;
    }
    x0 = max_u64(a.x, b.x);
    y0 = max_u64(a.y, b.y);
    x1 = min_u64(ax1, bx1);
    y1 = min_u64(ay1, by1);
    if (x1 <= x0 || y1 <= y0) {
        return 0;
    }
    out->x = x0;
    out->y = y0;
    out->w = x1 - x0;
    out->h = y1 - y0;
    return 1;
}

void surface_extent(uint64_t *width, uint64_t *height, uint64_t *pitch, uint64_t *bpp) {
    struct framebuffer_info fb = framebuffer_get_info();
    const gpu_device_t *gpu = gpu_get_device(gpu_active_index());
    uint64_t w = GPU_SW_WIDTH;
    uint64_t h = GPU_SW_HEIGHT;
    uint64_t p = GPU_SW_PITCH;
    uint64_t b = GPU_SW_BPP;
    if (fb.ready && fb.width != 0ULL && fb.height != 0ULL) {
        w = fb.width;
        h = fb.height;
        p = fb.pitch;
        b = fb.bpp ? fb.bpp : 32ULL;
    } else if (gpu != 0 && gpu->has_framebuffer && gpu->width != 0U && gpu->height != 0U) {
        w = gpu->width;
        h = gpu->height;
        p = gpu->pitch;
        b = gpu->bpp ? gpu->bpp : 32U;
    }
    if (width) {
        *width = w;
    }
    if (height) {
        *height = h;
    }
    if (pitch) {
        *pitch = p;
    }
    if (bpp) {
        *bpp = b;
    }
}

struct gui_rect surface_bounds(void) {
    struct gui_rect r;
    uint64_t w;
    uint64_t h;
    surface_extent(&w, &h, 0, 0);
    r.x = 0ULL;
    r.y = 0ULL;
    r.w = w;
    r.h = h;
    return r;
}

struct gui_rect surface_clip_current(void) {
    if (clip_depth == 0U) {
        return surface_bounds();
    }
    return clip_stack[clip_depth - 1U];
}

void gui_set_status(uint32_t status) {
    last_status = status;
}

void gui_note_paint(void) {
    if (paint_count < 0xFFFFFFFFU) {
        paint_count = paint_count + 1U;
    }
}

void compositor_reset(void) {
    uint32_t i;
    clip_depth = 0U;
    dirty_count = 0U;
    paint_count = 0U;
    frame_count = 0U;
    last_status = GUI_STATUS_OK;
    damage_full = 0U;
    damage_clip = 0U;
    for (i = 0U; i < (uint32_t)(GPU_SW_WIDTH * GPU_SW_HEIGHT); i++) {
        back_pixels[i] = 0U;
    }
}

int surface_back_read(uint64_t x, uint64_t y, uint32_t *out) {
    uint32_t idx;
    if (x >= (uint64_t)GPU_SW_WIDTH || y >= (uint64_t)GPU_SW_HEIGHT || !out) {
        return -1;
    }
    idx = (uint32_t)y * (uint32_t)GPU_SW_WIDTH + (uint32_t)x;
    *out = back_pixels[idx];
    return 0;
}

int surface_back_write(uint64_t x, uint64_t y, uint32_t color) {
    uint32_t idx;
    if (x >= (uint64_t)GPU_SW_WIDTH || y >= (uint64_t)GPU_SW_HEIGHT) {
        return -1;
    }
    idx = (uint32_t)y * (uint32_t)GPU_SW_WIDTH + (uint32_t)x;
    back_pixels[idx] = color;
    return 0;
}

int damage_clip_active(void) {
    return damage_clip != 0U ? 1 : 0;
}

uint32_t damage_overflow(void) {
    return damage_full;
}

void damage_clear(void) {
    dirty_count = 0U;
    damage_full = 0U;
}

void surface_mark_full_dirty(void) {
    dirty_list[0] = surface_bounds();
    dirty_count = 1U;
    damage_full = 1U;
}

void damage_begin(void) {
    damage_clip = 1U;
}

void damage_end(void) {
    damage_clip = 0U;
    damage_clear();
}

int damage_intersects(uint64_t x, uint64_t y, uint64_t w, uint64_t h) {
    struct gui_rect req;
    struct gui_rect hit;
    uint32_t i;
    if (damage_full != 0U) {
        return 1;
    }
    if (dirty_count == 0U) {
        return 0;
    }
    req.x = x;
    req.y = y;
    req.w = w;
    req.h = h;
    for (i = 0U; i < dirty_count; i++) {
        if (surface_intersect(req, dirty_list[i], &hit)) {
            return 1;
        }
    }
    return 0;
}

int surface_damage(uint64_t x, uint64_t y, uint64_t w, uint64_t h) {
    return damage_add_rect(x, y, w, h);
}

const struct gui_rect *compositor_dirty_at(uint32_t index) {
    if (index >= dirty_count) {
        return 0;
    }
    return &dirty_list[index];
}

uint32_t gui_status(void) {
    return last_status;
}

uint32_t gui_paints(void) {
    return paint_count;
}

uint32_t compositor_dirty_count(void) {
    return dirty_count;
}

int32_t damage_rect_count(void) {
    return (int32_t)dirty_count;
}

int32_t damage_is_full(void) {
    return damage_full != 0U ? 1 : 0;
}

int damage_get_rect(int32_t index, int32_t *dx, int32_t *dy, int32_t *dw, int32_t *dh) {
    const struct gui_rect *r;
    if (index < 0 || (uint32_t)index >= dirty_count) {
        return 0;
    }
    r = &dirty_list[(uint32_t)index];
    if (dx) {
        *dx = (int32_t)r->x;
    }
    if (dy) {
        *dy = (int32_t)r->y;
    }
    if (dw) {
        *dw = (int32_t)r->w;
    }
    if (dh) {
        *dh = (int32_t)r->h;
    }
    return 1;
}

int damage_consume_rect(int32_t index) {
    int32_t count = damage_rect_count();
    int32_t i;
    if (index < 0 || index >= count) {
        return 0;
    }
    for (i = index; i + 1 < count; i++) {
        dirty_list[i] = dirty_list[i + 1];
    }
    dirty_count -= 1U;
    return 1;
}

int damage_get_rect_struct(int32_t index, int32_t *dx, int32_t *dy, int32_t *dw, int32_t *dh) {
    return damage_get_rect(index, dx, dy, dw, dh);
}

uint32_t compositor_clip_depth(void) {
    return clip_depth;
}

uint32_t compositor_frames(void) {
    return frame_count;
}

int compositor_clip_push(uint64_t x, uint64_t y, uint64_t w, uint64_t h) {
    struct gui_rect req;
    struct gui_rect hit;
    if (clip_depth >= GUI_CLIP_DEPTH) {
        last_status = GUI_STATUS_FULL;
        return -1;
    }
    req.x = x;
    req.y = y;
    req.w = w;
    req.h = h;
    if (!surface_intersect(req, surface_clip_current(), &hit) ||
        !surface_intersect(hit, surface_bounds(), &hit)) {
        last_status = GUI_STATUS_CLIP;
        return -1;
    }
    clip_stack[clip_depth] = hit;
    clip_depth = clip_depth + 1U;
    last_status = GUI_STATUS_OK;
    return 0;
}

int compositor_clip_pop(void) {
    if (clip_depth == 0U) {
        last_status = GUI_STATUS_RANGE;
        return -1;
    }
    clip_depth = clip_depth - 1U;
    last_status = GUI_STATUS_OK;
    return 0;
}
