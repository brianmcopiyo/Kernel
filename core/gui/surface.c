#include "surface.h"
#include "cursor.h"
#include "../gpu.h"
#include "../smp.h"
#include "../../drivers/gpu/framebuffer.h"
#include "../../drivers/gpu/font.h"
#include "../textmetric.h"

extern spinlock_t gpu_lock;

static struct gui_rect clip_stack[GUI_CLIP_DEPTH];
static uint32_t clip_depth;
static struct gui_rect dirty_list[GUI_DIRTY_MAX];
static uint32_t dirty_count;
static uint32_t paint_count;
static uint32_t frame_count;
static uint32_t last_status;
static uint32_t damage_full;
static uint32_t damage_clip;
static uint32_t back_pixels[GPU_SW_WIDTH * GPU_SW_HEIGHT];

static uint64_t max_u64(uint64_t a, uint64_t b) {
    return a > b ? a : b;
}

static uint64_t min_u64(uint64_t a, uint64_t b) {
    return a < b ? a : b;
}

static int span_end(uint64_t origin, uint64_t length, uint64_t *out) {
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

static struct gui_rect surface_bounds(void) {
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

static int rects_tightly_mergeable(struct gui_rect a, struct gui_rect b) {
    uint64_t ax1;
    uint64_t ay1;
    uint64_t bx1;
    uint64_t by1;
    uint64_t ux0;
    uint64_t uy0;
    uint64_t ux1;
    uint64_t uy1;
    uint64_t union_area;
    uint64_t sum_area;
    int touch_x;
    int touch_y;
    if (a.w == 0ULL || a.h == 0ULL || b.w == 0ULL || b.h == 0ULL) {
        return 0;
    }
    if (!span_end(a.x, a.w, &ax1) || !span_end(a.y, a.h, &ay1) || !span_end(b.x, b.w, &bx1) ||
        !span_end(b.y, b.h, &by1)) {
        return 0;
    }
    touch_x = (ax1 >= b.x && bx1 >= a.x) ? 1 : 0;
    touch_y = (ay1 >= b.y && by1 >= a.y) ? 1 : 0;
    if (!touch_x && !touch_y) {
        return 0;
    }
    ux0 = min_u64(a.x, b.x);
    uy0 = min_u64(a.y, b.y);
    ux1 = max_u64(ax1, bx1);
    uy1 = max_u64(ay1, by1);
    if (ux1 <= ux0 || uy1 <= uy0) {
        return 0;
    }
    union_area = (ux1 - ux0) * (uy1 - uy0);
    sum_area = a.w * a.h + b.w * b.h;
    return union_area <= sum_area + (sum_area / 4ULL) + 256ULL ? 1 : 0;
}

static void merge_into(struct gui_rect *dst, struct gui_rect src) {
    uint64_t dx1;
    uint64_t dy1;
    uint64_t sx1;
    uint64_t sy1;
    if (!dst || !span_end(dst->x, dst->w, &dx1) || !span_end(dst->y, dst->h, &dy1) ||
        !span_end(src.x, src.w, &sx1) || !span_end(src.y, src.h, &sy1)) {
        return;
    }
    dst->x = min_u64(dst->x, src.x);
    dst->y = min_u64(dst->y, src.y);
    dst->w = max_u64(dx1, sx1) - dst->x;
    dst->h = max_u64(dy1, sy1) - dst->y;
}

int damage_add_rect(uint64_t x, uint64_t y, uint64_t w, uint64_t h) {
    struct gui_rect req;
    struct gui_rect hit;
    uint32_t i;
    if (damage_full != 0U) {
        last_status = GUI_STATUS_OK;
        return 0;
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
    for (i = 0U; i < dirty_count; i++) {
        if (rects_tightly_mergeable(dirty_list[i], hit)) {
            merge_into(&dirty_list[i], hit);
            last_status = GUI_STATUS_OK;
            return 0;
        }
    }
    if (dirty_count >= GUI_DIRTY_MAX) {
        dirty_list[0] = surface_bounds();
        dirty_count = 1U;
        damage_full = 1U;
        last_status = GUI_STATUS_OK;
        return 0;
    }
    dirty_list[dirty_count] = hit;
    dirty_count = dirty_count + 1U;
    last_status = GUI_STATUS_OK;
    return 0;
}

void surface_mark_dirty(int32_t x, int32_t y, int32_t w, int32_t h) {
    uint64_t sw;
    uint64_t sh;
    int32_t x0;
    int32_t y0;
    int32_t x1;
    int32_t y1;
    if (w <= 0 || h <= 0) {
        return;
    }
    if (damage_full != 0U) {
        return;
    }
    surface_extent(&sw, &sh, 0, 0);
    if (sw == 0ULL || sh == 0ULL) {
        return;
    }
    x0 = x < 0 ? 0 : x;
    y0 = y < 0 ? 0 : y;
    x1 = x + w;
    y1 = y + h;
    if (x1 < 0 || y1 < 0) {
        return;
    }
    if ((uint64_t)x0 >= sw || (uint64_t)y0 >= sh) {
        return;
    }
    if ((uint64_t)x1 > sw) {
        x1 = (int32_t)sw;
    }
    if ((uint64_t)y1 > sh) {
        y1 = (int32_t)sh;
    }
    if (x1 <= x0 || y1 <= y0) {
        return;
    }
    if (dirty_count >= GUI_DIRTY_MAX) {
        dirty_list[0] = surface_bounds();
        dirty_count = 1U;
        damage_full = 1U;
        return;
    }
    (void)damage_add_rect((uint64_t)x0, (uint64_t)y0, (uint64_t)(x1 - x0), (uint64_t)(y1 - y0));
}

int damage_add_span(uint64_t x, uint64_t y, uint64_t w) {
    return damage_add_rect(x, y, w, 1ULL);
}

int compositor_invalidate(uint64_t x, uint64_t y, uint64_t w, uint64_t h) {
    return damage_add_rect(x, y, w, h);
}

int surface_in_bounds(uint64_t x, uint64_t y) {
    struct gui_rect clip = surface_clip_current();
    uint64_t x1;
    uint64_t y1;
    uint64_t sw;
    uint64_t sh;
    surface_extent(&sw, &sh, 0, 0);
    if (x >= sw || y >= sh) {
        return 0;
    }
    if (!span_end(clip.x, clip.w, &x1) || !span_end(clip.y, clip.h, &y1)) {
        return 0;
    }
    return (x >= clip.x && y >= clip.y && x < x1 && y < y1) ? 1 : 0;
}

uint64_t surface_pixel_offset(uint64_t x, uint64_t y) {
    uint64_t pitch;
    uint64_t bpp;
    uint64_t off;
    if (!surface_in_bounds(x, y)) {
        last_status = GUI_STATUS_CLIP;
        return 0ULL;
    }
    surface_extent(0, 0, &pitch, &bpp);
    off = font_scanline_offset(x, y, pitch, bpp);
    last_status = GUI_STATUS_OK;
    return off;
}

static void surface_fill_hit(struct gui_rect hit, uint32_t color) {
    struct gui_rect back;
    struct gui_rect composed;
    uint64_t px;
    uint64_t py;
    back.x = 0ULL;
    back.y = 0ULL;
    back.w = (uint64_t)GPU_SW_WIDTH;
    back.h = (uint64_t)GPU_SW_HEIGHT;
    if (surface_intersect(hit, back, &composed)) {
        for (py = composed.y; py < composed.y + composed.h; py++) {
            for (px = composed.x; px < composed.x + composed.w; px++) {
                (void)surface_back_write(px, py, color);
            }
        }
    }
}

int surface_fill(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint32_t color) {
    struct gui_rect req;
    struct gui_rect hit;
    req.x = x;
    req.y = y;
    req.w = w;
    req.h = h;
    if (!surface_intersect(req, surface_clip_current(), &hit) ||
        !surface_intersect(hit, surface_bounds(), &hit)) {
        last_status = GUI_STATUS_CLIP;
        return -1;
    }
    if (damage_clip != 0U && damage_full == 0U && dirty_count > 0U) {
        uint32_t i;
        uint32_t any = 0U;
        struct gui_rect slice;
        for (i = 0U; i < dirty_count; i++) {
            if (surface_intersect(hit, dirty_list[i], &slice)) {
                surface_fill_hit(slice, color);
                any = 1U;
            }
        }
        if (any == 0U) {
            last_status = GUI_STATUS_CLIP;
            return -1;
        }
        gui_note_paint();
        last_status = GUI_STATUS_OK;
        return 0;
    }
    surface_fill_hit(hit, color);
    (void)compositor_invalidate(hit.x, hit.y, hit.w, hit.h);
    gui_note_paint();
    last_status = GUI_STATUS_OK;
    return 0;
}

int surface_blit(uint64_t dx, uint64_t dy, uint64_t sx, uint64_t sy, uint64_t w, uint64_t h) {
    uint64_t col;
    uint64_t row;
    if (w == 0ULL || h == 0ULL || dx > (~0ULL - w) || dy > (~0ULL - h) ||
        sx > (~0ULL - w) || sy > (~0ULL - h)) {
        last_status = GUI_STATUS_RANGE;
        return -1;
    }
    for (row = 0ULL; row < h; row++) {
        for (col = 0ULL; col < w; col++) {
            uint32_t color = 0U;
            uint64_t x = dx + col;
            uint64_t y = dy + row;
            if (!surface_in_bounds(x, y)) {
                continue;
            }
            if (surface_back_read(sx + col, sy + row, &color) != 0) {
                continue;
            }
            (void)surface_back_write(x, y, color);
        }
    }
    (void)compositor_invalidate(dx, dy, w, h);
    gui_note_paint();
    last_status = GUI_STATUS_OK;
    return 0;
}

int surface_border(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint32_t color) {
    uint64_t x1;
    uint64_t y1;
    if (!span_end(x, w, &x1) || !span_end(y, h, &y1) || w < GUI_BORDER_PX || h < GUI_BORDER_PX) {
        last_status = GUI_STATUS_RANGE;
        return -1;
    }
    if (surface_fill(x, y, w, GUI_BORDER_PX, color) != 0) {
        return -1;
    }
    if (surface_fill(x, y1 - GUI_BORDER_PX, w, GUI_BORDER_PX, color) != 0) {
        return -1;
    }
    if (surface_fill(x, y, GUI_BORDER_PX, h, color) != 0) {
        return -1;
    }
    return surface_fill(x1 - GUI_BORDER_PX, y, GUI_BORDER_PX, h, color);
}

int compositor_present(void) {
    uint32_t i;
    uint32_t was = gui_cursor_visible();
    gui_cursor_restore_under();
    spinlock_acquire(&gpu_lock);
    for (i = 0U; i < dirty_count; i++) {
        uint64_t x;
        uint64_t y;
        uint64_t x1;
        uint64_t y1;
        (void)surface_pixel_offset(dirty_list[i].x, dirty_list[i].y);
        if (!span_end(dirty_list[i].x, dirty_list[i].w, &x1) ||
            !span_end(dirty_list[i].y, dirty_list[i].h, &y1)) {
            continue;
        }
        for (y = dirty_list[i].y; y < y1; y++) {
            for (x = dirty_list[i].x; x < x1; x++) {
                uint32_t color = 0U;
                if (surface_back_read(x, y, &color) == 0) {
                    framebuffer_put_pixel(x, y, color);
                }
            }
        }
    }
    spinlock_release(&gpu_lock);
    damage_clear();
    if (was) {
        gui_cursor_draw_overlay();
    }
    last_status = GUI_STATUS_OK;
    return 0;
}

int compositor_flush(void) {
    if (compositor_present() != 0) {
        return -1;
    }
    if (frame_count < 0xFFFFFFFFU) {
        frame_count = frame_count + 1U;
    }
    last_status = GUI_STATUS_OK;
    return 0;
}
