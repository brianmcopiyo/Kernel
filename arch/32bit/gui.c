#include "gui.h"
#include "video.h"
#include "priv.h"
#include "../variant.h"

static struct gui32_rect clip_stack[GUI32_CLIP_DEPTH];
static uint32_t clip_depth;
static struct gui32_rect dirty_list[GUI32_DIRTY_MAX];
static uint32_t dirty_count;
static struct gui32_window windows[GUI32_WINDOW_MAX];
static uint32_t window_count;
static uint32_t focus_id;
static uint32_t paint_count;
static uint32_t frame_count;
static uint32_t last_status;

static uint32_t max_u32(uint32_t a, uint32_t b) {
    return a > b ? a : b;
}

static uint32_t min_u32(uint32_t a, uint32_t b) {
    return a < b ? a : b;
}

static int rect_end(uint32_t origin, uint32_t length, uint32_t *out) {
    if (length == 0U || out == 0) {
        return 0;
    }
    if (!variant_span32_ok(origin, length)) {
        return 0;
    }
    *out = origin + length;
    return 1;
}

static int intersect_rect(struct gui32_rect a, struct gui32_rect b, struct gui32_rect *out) {
    uint32_t ax1;
    uint32_t ay1;
    uint32_t bx1;
    uint32_t by1;
    uint32_t x0;
    uint32_t y0;
    uint32_t x1;
    uint32_t y1;
    if (!out || !rect_end(a.x, a.w, &ax1) || !rect_end(a.y, a.h, &ay1) ||
        !rect_end(b.x, b.w, &bx1) || !rect_end(b.y, b.h, &by1)) {
        return 0;
    }
    x0 = max_u32(a.x, b.x);
    y0 = max_u32(a.y, b.y);
    x1 = min_u32(ax1, bx1);
    y1 = min_u32(ay1, by1);
    if (x1 <= x0 || y1 <= y0) {
        return 0;
    }
    out->x = x0;
    out->y = y0;
    out->w = x1 - x0;
    out->h = y1 - y0;
    return 1;
}

static struct gui32_rect surface_rect(void) {
    struct gui32_rect r;
    r.x = 0U;
    r.y = 0U;
    r.w = fb32_width();
    r.h = fb32_height();
    return r;
}

static struct gui32_rect current_clip(void) {
    if (clip_depth == 0U) {
        return surface_rect();
    }
    return clip_stack[clip_depth - 1U];
}

static int apply_fb_clip(struct gui32_rect r) {
    uint32_t x1;
    uint32_t y1;
    if (!rect_end(r.x, r.w, &x1) || !rect_end(r.y, r.h, &y1)) {
        return 0;
    }
    return fb32_set_clip(r.x, r.y, x1, y1) == 0;
}

static int rects_overlap(struct gui32_rect a, struct gui32_rect b) {
    struct gui32_rect t;
    return intersect_rect(a, b, &t);
}

static void merge_into(struct gui32_rect *dst, struct gui32_rect src) {
    uint32_t dx1;
    uint32_t dy1;
    uint32_t sx1;
    uint32_t sy1;
    if (!dst || !rect_end(dst->x, dst->w, &dx1) || !rect_end(dst->y, dst->h, &dy1) ||
        !rect_end(src.x, src.w, &sx1) || !rect_end(src.y, src.h, &sy1)) {
        return;
    }
    dst->x = min_u32(dst->x, src.x);
    dst->y = min_u32(dst->y, src.y);
    dst->w = max_u32(dx1, sx1) - dst->x;
    dst->h = max_u32(dy1, sy1) - dst->y;
}

static int priv_ok(void) {
    if (priv32_is_user()) {
        last_status = GUI32_STATUS_RANGE;
        return 0;
    }
    return 1;
}

void gui32_init(void) {
    uint32_t i;
    clip_depth = 0U;
    dirty_count = 0U;
    window_count = 0U;
    focus_id = 0U;
    paint_count = 0U;
    frame_count = 0U;
    last_status = GUI32_STATUS_OK;
    for (i = 0U; i < GUI32_WINDOW_MAX; i++) {
        windows[i].used = 0U;
        windows[i].focused = 0U;
        windows[i].x = 0U;
        windows[i].y = 0U;
        windows[i].w = 0U;
        windows[i].h = 0U;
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

int gui32_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color) {
    struct gui32_rect req;
    struct gui32_rect hit;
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
    if (fb32_fill(hit.x, hit.y, hit.w, hit.h, color) != 0) {
        last_status = GUI32_STATUS_CLIP;
        return -1;
    }
    (void)gui32_dirty_mark(hit.x, hit.y, hit.w, hit.h);
    if (paint_count < 0xFFFFFFFFU) {
        paint_count = paint_count + 1U;
    }
    last_status = GUI32_STATUS_OK;
    return 0;
}

int gui32_border(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color) {
    uint32_t x1;
    uint32_t y1;
    if (!priv_ok()) {
        return -1;
    }
    if (!rect_end(x, w, &x1) || !rect_end(y, h, &y1) || w < GUI32_BORDER_PX || h < GUI32_BORDER_PX) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    if (gui32_fill(x, y, w, GUI32_BORDER_PX, color) != 0) {
        return -1;
    }
    if (gui32_fill(x, y1 - GUI32_BORDER_PX, w, GUI32_BORDER_PX, color) != 0) {
        return -1;
    }
    if (gui32_fill(x, y, GUI32_BORDER_PX, h, color) != 0) {
        return -1;
    }
    return gui32_fill(x1 - GUI32_BORDER_PX, y, GUI32_BORDER_PX, h, color);
}

int gui32_frame(uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
    uint32_t inner_x;
    uint32_t inner_y;
    uint32_t inner_w;
    uint32_t inner_h;
    uint32_t y1;
    if (!priv_ok()) {
        return -1;
    }
    if (!rect_end(y, h, &y1) || w < 4U || h < (GUI32_TITLE_PX + GUI32_STATUS_PX + 4U)) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    if (gui32_fill(x, y, w, h, GUI32_COLOR_CLIENT) != 0) {
        return -1;
    }
    if (gui32_fill(x, y, w, GUI32_TITLE_PX, GUI32_COLOR_TITLE) != 0) {
        return -1;
    }
    if (gui32_fill(x, y1 - GUI32_STATUS_PX, w, GUI32_STATUS_PX, GUI32_COLOR_STATUS) != 0) {
        return -1;
    }
    if (gui32_border(x, y, w, h, GUI32_COLOR_FRAME) != 0) {
        return -1;
    }
    inner_x = x + GUI32_BORDER_PX;
    inner_y = y + GUI32_TITLE_PX;
    inner_w = w - 2U;
    inner_h = h - GUI32_TITLE_PX - GUI32_STATUS_PX;
    if (inner_w == 0U || inner_h == 0U) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    (void)type32_plot_char(inner_x / (type32_char_adv() == 0U ? 1U : type32_char_adv()),
                           inner_y / (type32_line_leading() == 0U ? 1U : type32_line_leading()),
                           0);
    last_status = GUI32_STATUS_OK;
    return 0;
}

int gui32_flush(void) {
    uint32_t i;
    if (!priv_ok()) {
        return -1;
    }
    for (i = 0U; i < dirty_count; i++) {
        (void)fb32_pixel_offset(dirty_list[i].x, dirty_list[i].y);
    }
    dirty_count = 0U;
    if (frame_count < 0xFFFFFFFFU) {
        frame_count = frame_count + 1U;
    }
    last_status = GUI32_STATUS_OK;
    return 0;
}

uint32_t ui32_window_count(void) {
    return window_count;
}

uint32_t ui32_focus(void) {
    return focus_id;
}

int ui32_window_open(uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
    uint32_t i;
    struct gui32_rect req;
    struct gui32_rect hit;
    if (!priv_ok()) {
        return -1;
    }
    req.x = x;
    req.y = y;
    req.w = w;
    req.h = h;
    if (!intersect_rect(req, surface_rect(), &hit) || hit.w < 8U || hit.h < (GUI32_TITLE_PX + GUI32_STATUS_PX + 4U)) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    for (i = 0U; i < GUI32_WINDOW_MAX; i++) {
        if (windows[i].used == 0U) {
            windows[i].used = 1U;
            windows[i].x = hit.x;
            windows[i].y = hit.y;
            windows[i].w = hit.w;
            windows[i].h = hit.h;
            window_count = window_count + 1U;
            return ui32_window_focus(i);
        }
    }
    last_status = GUI32_STATUS_FULL;
    return -1;
}

int ui32_window_focus(uint32_t id) {
    uint32_t i;
    if (!priv_ok()) {
        return -1;
    }
    if (id >= GUI32_WINDOW_MAX || windows[id].used == 0U) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    for (i = 0U; i < GUI32_WINDOW_MAX; i++) {
        windows[i].focused = 0U;
    }
    windows[id].focused = 1U;
    focus_id = id;
    last_status = GUI32_STATUS_OK;
    return 0;
}

int ui32_panel_draw(uint32_t id) {
    if (!priv_ok()) {
        return -1;
    }
    if (id >= GUI32_WINDOW_MAX || windows[id].used == 0U) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    return gui32_frame(windows[id].x, windows[id].y, windows[id].w, windows[id].h);
}

int ui32_meter(uint32_t id, uint32_t percent) {
    uint32_t bar_x;
    uint32_t bar_y;
    uint32_t bar_w;
    uint32_t bar_h;
    uint32_t fill_w;
    uint32_t prod;
    if (!priv_ok()) {
        return -1;
    }
    if (id >= GUI32_WINDOW_MAX || windows[id].used == 0U || percent > 100U) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    bar_x = windows[id].x + 4U;
    bar_y = windows[id].y + windows[id].h - GUI32_STATUS_PX + 4U;
    bar_w = windows[id].w > 8U ? windows[id].w - 8U : 1U;
    bar_h = 4U;
    if (!variant_mul32_ok(bar_w, percent, &prod)) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    fill_w = prod / 100U;
    if (fill_w == 0U && percent > 0U) {
        fill_w = 1U;
    }
    if (fill_w > bar_w) {
        fill_w = bar_w;
    }
    if (gui32_fill(bar_x, bar_y, bar_w, bar_h, GUI32_COLOR_FRAME) != 0) {
        return -1;
    }
    if (fill_w > 0U && gui32_fill(bar_x, bar_y, fill_w, bar_h, GUI32_COLOR_METER) != 0) {
        return -1;
    }
    last_status = GUI32_STATUS_OK;
    return 0;
}

int gui32_self_test(void) {
    uint32_t off;
    uint32_t pitch;
    gui32_init();
    priv32_enter_kernel();
    (void)fb32_set_mode(320U, 200U, FB32_FMT_XRGB8888);
    gui32_init();
    if (gui32_clip_push(8U, 8U, 64U, 48U) != 0 || gui32_clip_depth() != 1U) {
        return -1;
    }
    if (gui32_fill(10U, 10U, 16U, 16U, GUI32_COLOR_ACCENT) != 0 || gui32_dirty_count() == 0U) {
        return -1;
    }
    if (gui32_fill(0U, 0U, 4U, 4U, 0U) == 0) {
        return -1;
    }
    if (gui32_pixel_ok(0U, 0U) || !gui32_pixel_ok(10U, 10U)) {
        return -1;
    }
    pitch = fb32_pitch();
    off = gui32_pixel_offset(10U, 10U);
    if (pitch == 0U || off != (10U * pitch + 10U * (fb32_bpp() / 8U))) {
        return -1;
    }
    if (gui32_clip_pop() != 0) {
        return -1;
    }
    if (ui32_window_open(16U, 16U, 120U, 80U) != 0 || ui32_panel_draw(0U) != 0) {
        return -1;
    }
    if (ui32_meter(0U, 40U) != 0 || gui32_flush() != 0 || gui32_dirty_count() != 0U) {
        return -1;
    }
    if (gui32_frames() == 0U || gui32_paints() == 0U) {
        return -1;
    }
    return 0;
}
