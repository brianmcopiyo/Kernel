#include "surface_internal.h"

static int32_t sbox_min(int32_t a, int32_t b) {
    return a < b ? a : b;
}

static int32_t sbox_max(int32_t a, int32_t b) {
    return a > b ? a : b;
}

static int sbox_contains_box(span_box_t outer, span_box_t inner) {
    if (outer.w <= 0 || outer.h <= 0 || inner.w <= 0 || inner.h <= 0) {
        return 0;
    }
    return (inner.x >= outer.x && inner.y >= outer.y && inner.x + inner.w <= outer.x + outer.w &&
            inner.y + inner.h <= outer.y + outer.h)
               ? 1
               : 0;
}

static int sbox_identical(span_box_t a, span_box_t b) {
    return (a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h) ? 1 : 0;
}

void surface_queue_rect_dedup(span_box_t *list, int32_t *count, int32_t *full_flag, int32_t max_items,
                              span_box_t cand, int32_t sw, int32_t sh) {
    int32_t x0;
    int32_t y0;
    int32_t x1;
    int32_t y1;
    int32_t i;
    span_box_t norm;
    if (!list || !count || !full_flag || max_items <= 0 || sw <= 0 || sh <= 0) {
        return;
    }
    if (cand.w <= 0 || cand.h <= 0) {
        return;
    }
    x0 = sbox_max(0, cand.x);
    y0 = sbox_max(0, cand.y);
    x1 = sbox_min(sw, cand.x + cand.w);
    y1 = sbox_min(sh, cand.y + cand.h);
    if (x1 <= x0 || y1 <= y0) {
        return;
    }
    norm.x = x0;
    norm.y = y0;
    norm.w = x1 - x0;
    norm.h = y1 - y0;
    for (i = 0; i < *count; i++) {
        if (sbox_identical(list[i], norm) || sbox_contains_box(list[i], norm)) {
            return;
        }
        if (sbox_contains_box(norm, list[i])) {
            list[i] = norm;
            return;
        }
    }
    if (*count < max_items) {
        list[*count] = norm;
        *count += 1;
    } else {
        *full_flag = 1;
    }
}

int rects_tightly_mergeable(struct gui_rect a, struct gui_rect b) {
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
    uint64_t x_gap;
    uint64_t y_gap;
    int a_cursor;
    int b_cursor;
    if (a.w == 0ULL || a.h == 0ULL || b.w == 0ULL || b.h == 0ULL) {
        return 0;
    }
    if (!span_end(a.x, a.w, &ax1) || !span_end(a.y, a.h, &ay1) || !span_end(b.x, b.w, &bx1) ||
        !span_end(b.y, b.h, &by1)) {
        return 0;
    }
    if (ax1 < b.x) {
        x_gap = b.x - ax1;
    } else if (bx1 < a.x) {
        x_gap = a.x - bx1;
    } else {
        x_gap = 0ULL;
    }
    if (ay1 < b.y) {
        y_gap = b.y - ay1;
    } else if (by1 < a.y) {
        y_gap = a.y - by1;
    } else {
        y_gap = 0ULL;
    }
    if (x_gap > 1ULL || y_gap > 1ULL) {
        return 0;
    }
    if (x_gap > 0ULL && y_gap > 0ULL) {
        return 0;
    }
    a_cursor = (a.w <= 16ULL && a.h <= 16ULL) ? 1 : 0;
    b_cursor = (b.w <= 16ULL && b.h <= 16ULL) ? 1 : 0;
    if (a_cursor || b_cursor) {
        if (x_gap > 0ULL || y_gap > 0ULL) {
            return 0;
        }
        if ((a_cursor && !b_cursor) || (b_cursor && !a_cursor)) {
            return 0;
        }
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

void merge_into(struct gui_rect *dst, struct gui_rect src) {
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
    span_box_t boxes[GUI_DIRTY_MAX];
    span_box_t cand;
    int32_t count;
    int32_t full_flag;
    int32_t i;
    int32_t prev_count;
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
    count = 0;
    full_flag = 0;
    prev_count = (int32_t)dirty_count;
    for (i = 0; i < prev_count && i < (int32_t)GUI_DIRTY_MAX; i++) {
        boxes[i].x = (int32_t)dirty_list[i].x;
        boxes[i].y = (int32_t)dirty_list[i].y;
        boxes[i].w = (int32_t)dirty_list[i].w;
        boxes[i].h = (int32_t)dirty_list[i].h;
        count += 1;
    }
    cand.x = x;
    cand.y = y;
    cand.w = w;
    cand.h = h;
    surface_queue_rect_dedup(boxes, &count, &full_flag, (int32_t)GUI_DIRTY_MAX, cand, (int32_t)sw, (int32_t)sh);
    if (full_flag) {
        dirty_list[0] = surface_bounds();
        dirty_count = 1U;
        damage_full = 1U;
        return;
    }
    if (count <= prev_count) {
        dirty_count = (uint32_t)count;
        for (i = 0; i < count; i++) {
            dirty_list[i].x = (uint64_t)boxes[i].x;
            dirty_list[i].y = (uint64_t)boxes[i].y;
            dirty_list[i].w = (uint64_t)boxes[i].w;
            dirty_list[i].h = (uint64_t)boxes[i].h;
        }
        return;
    }
    (void)damage_add_rect((uint64_t)boxes[count - 1].x, (uint64_t)boxes[count - 1].y,
                          (uint64_t)boxes[count - 1].w, (uint64_t)boxes[count - 1].h);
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

void surface_fill_hit(struct gui_rect hit, uint32_t color) {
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
