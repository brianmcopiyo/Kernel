#include "internal.h"

struct gui32_rect clip_stack[GUI32_CLIP_DEPTH];
uint32_t clip_depth;
struct gui32_rect dirty_list[GUI32_DIRTY_MAX];
uint32_t dirty_count;
struct gui32_window windows[GUI32_WINDOW_MAX];
uint32_t window_count;
uint32_t focus_id;
uint32_t paint_count;
uint32_t frame_count;
uint32_t last_status;
uint32_t z_top;
uint32_t theme_id;
struct gui32_palette palette;
uint32_t cursor_px;
uint32_t cursor_py;
uint32_t cursor_on;
uint32_t cursor_saved;
uint32_t cursor_off[GUI32_CURSOR_CELLS];
uint32_t cursor_color[GUI32_CURSOR_CELLS];

void gui32_init(void) {
    uint32_t i;
    clip_depth = 0U;
    dirty_count = 0U;
    window_count = 0U;
    focus_id = 0U;
    paint_count = 0U;
    frame_count = 0U;
    last_status = GUI32_STATUS_OK;
    z_top = 0U;
    cursor_px = 0U;
    cursor_py = 0U;
    cursor_on = 0U;
    cursor_saved = 0U;
    apply_theme(GUI32_THEME_DARK);
    for (i = 0U; i < GUI32_WINDOW_MAX; i++) {
        windows[i].used = 0U;
        windows[i].focused = 0U;
        windows[i].minimized = 0U;
        windows[i].z = 0U;
        windows[i].x = 0U;
        windows[i].y = 0U;
        windows[i].w = 0U;
        windows[i].h = 0U;
        windows[i].rest_x = 0U;
        windows[i].rest_y = 0U;
        windows[i].rest_w = 0U;
        windows[i].rest_h = 0U;
    }
    (void)apply_fb_clip(surface_rect());
}

uint32_t gui32_status(void) {
    return last_status;
}

uint32_t gui32_dirty_count(void) {
    return dirty_count;
}

uint32_t gui32_clip_depth(void) {
    return clip_depth;
}

uint32_t gui32_paints(void) {
    return paint_count;
}

uint32_t gui32_frames(void) {
    return frame_count;
}

uint32_t gui32_theme(void) {
    return theme_id;
}

int gui32_pixel_ok(uint32_t x, uint32_t y) {
    struct gui32_rect clip;
    uint32_t x1;
    uint32_t y1;
    if (x >= fb32_width() || y >= fb32_height()) {
        return 0;
    }
    clip = current_clip();
    if (!rect_end(clip.x, clip.w, &x1) || !rect_end(clip.y, clip.h, &y1)) {
        return 0;
    }
    if (x < clip.x || y < clip.y || x >= x1 || y >= y1) {
        return 0;
    }
    return fb32_pixel_offset(x, y) != 0U || (x == 0U && y == 0U);
}

uint32_t gui32_pixel_offset(uint32_t x, uint32_t y) {
    if (!gui32_pixel_ok(x, y)) {
        last_status = GUI32_STATUS_CLIP;
        return 0U;
    }
    last_status = GUI32_STATUS_OK;
    return fb32_pixel_offset(x, y);
}

int gui32_clip_push(uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
    struct gui32_rect req;
    struct gui32_rect hit;
    if (!priv_ok()) {
        return -1;
    }
    if (clip_depth >= GUI32_CLIP_DEPTH) {
        last_status = GUI32_STATUS_FULL;
        return -1;
    }
    req.x = x;
    req.y = y;
    req.w = w;
    req.h = h;
    if (!intersect_rect(req, current_clip(), &hit) || !intersect_rect(hit, surface_rect(), &hit)) {
        last_status = GUI32_STATUS_CLIP;
        return -1;
    }
    if (!apply_fb_clip(hit)) {
        last_status = GUI32_STATUS_CLIP;
        return -1;
    }
    clip_stack[clip_depth] = hit;
    clip_depth = clip_depth + 1U;
    last_status = GUI32_STATUS_OK;
    return 0;
}

int gui32_clip_pop(void) {
    if (!priv_ok()) {
        return -1;
    }
    if (clip_depth == 0U) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    clip_depth = clip_depth - 1U;
    if (!apply_fb_clip(current_clip())) {
        last_status = GUI32_STATUS_CLIP;
        return -1;
    }
    last_status = GUI32_STATUS_OK;
    return 0;
}

int gui32_dirty_mark(uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
    struct gui32_rect req;
    struct gui32_rect hit;
    uint32_t i;
    if (!priv_ok()) {
        return -1;
    }
    req.x = x;
    req.y = y;
    req.w = w;
    req.h = h;
    if (!intersect_rect(req, current_clip(), &hit) || !intersect_rect(hit, surface_rect(), &hit)) {
        last_status = GUI32_STATUS_CLIP;
        return -1;
    }
    for (i = 0U; i < dirty_count; i++) {
        if (rects_overlap(dirty_list[i], hit)) {
            merge_into(&dirty_list[i], hit);
            last_status = GUI32_STATUS_OK;
            return 0;
        }
    }
    if (dirty_count >= GUI32_DIRTY_MAX) {
        merge_into(&dirty_list[0], hit);
        last_status = GUI32_STATUS_OK;
        return 0;
    }
    dirty_list[dirty_count] = hit;
    dirty_count = dirty_count + 1U;
    last_status = GUI32_STATUS_OK;
    return 0;
}

