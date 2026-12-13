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
static uint32_t z_top;
static uint32_t theme_id;
static struct gui32_palette palette;
static uint32_t cursor_px;
static uint32_t cursor_py;
static uint32_t cursor_on;
static uint32_t cursor_saved;
static uint32_t cursor_off[GUI32_CURSOR_CELLS];
static uint32_t cursor_color[GUI32_CURSOR_CELLS];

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

static void apply_theme(uint32_t theme) {
    theme_id = theme;
    if (theme == GUI32_THEME_LIGHT) {
        palette.frame = 0x00B0B8C0U;
        palette.title = 0x00E6EDF3U;
        palette.client = 0x00F4F6F8U;
        palette.accent = 0x002A6FDBU;
        palette.status = 0x00D0D6DCU;
        palette.meter = 0x0026A269U;
        palette.text = 0x00141820U;
        palette.button = 0x00D8DEE4U;
        palette.hover = 0x00C4CCD4U;
        palette.active = 0x002A6FDBU;
        return;
    }
    if (theme == GUI32_THEME_HIGH) {
        palette.frame = 0x00FFFF00U;
        palette.title = 0x00000000U;
        palette.client = 0x00000000U;
        palette.accent = 0x00FFFFFFU;
        palette.status = 0x00000000U;
        palette.meter = 0x00FFFF00U;
        palette.text = 0x00FFFFFFU;
        palette.button = 0x00000000U;
        palette.hover = 0x00FFFF00U;
        palette.active = 0x00FFFFFFU;
        return;
    }
    theme_id = GUI32_THEME_DARK;
    palette.frame = GUI32_COLOR_FRAME;
    palette.title = GUI32_COLOR_TITLE;
    palette.client = GUI32_COLOR_CLIENT;
    palette.accent = GUI32_COLOR_ACCENT;
    palette.status = GUI32_COLOR_STATUS;
    palette.meter = GUI32_COLOR_METER;
    palette.text = GUI32_COLOR_TEXT;
    palette.button = GUI32_COLOR_BUTTON;
    palette.hover = GUI32_COLOR_HOVER;
    palette.active = GUI32_COLOR_ACTIVE;
}

static int damage_rect(uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
    struct gui32_rect req;
    struct gui32_rect hit;
    uint32_t i;
    req.x = x;
    req.y = y;
    req.w = w;
    req.h = h;
    if (!intersect_rect(req, surface_rect(), &hit)) {
        return -1;
    }
    for (i = 0U; i < dirty_count; i++) {
        if (rects_overlap(dirty_list[i], hit)) {
            merge_into(&dirty_list[i], hit);
            return 0;
        }
    }
    if (dirty_count >= GUI32_DIRTY_MAX) {
        merge_into(&dirty_list[0], hit);
        return 0;
    }
    dirty_list[dirty_count] = hit;
    dirty_count = dirty_count + 1U;
    return 0;
}

static uint32_t window_height(const struct gui32_window *win) {
    if (!win) {
        return 0U;
    }
    if (win->minimized) {
        return GUI32_TITLE_PX + 2U;
    }
    return win->h;
}

static void restore_cursor(void) {
    uint32_t i;
    uint32_t row;
    uint32_t col;
    if (cursor_saved == 0U) {
        return;
    }
    i = 0U;
    for (row = 0U; row < GUI32_CURSOR_H; row++) {
        for (col = 0U; col < GUI32_CURSOR_W; col++) {
            uint32_t x = cursor_px + col;
            uint32_t y = cursor_py + row;
            (void)cursor_off[i];
            (void)fb32_put_pixel(x, y, cursor_color[i]);
            i++;
        }
    }
    cursor_saved = 0U;
}

static void save_cursor(void) {
    uint32_t i;
    uint32_t row;
    uint32_t col;
    i = 0U;
    for (row = 0U; row < GUI32_CURSOR_H; row++) {
        for (col = 0U; col < GUI32_CURSOR_W; col++) {
            uint32_t x = cursor_px + col;
            uint32_t y = cursor_py + row;
            cursor_off[i] = fb32_pixel_offset(x, y);
            cursor_color[i] = palette.client;
            i++;
        }
    }
    cursor_saved = 1U;
}

static void draw_cursor(void) {
    uint32_t row;
    uint32_t col;
    if (cursor_on == 0U) {
        return;
    }
    save_cursor();
    for (row = 0U; row < GUI32_CURSOR_H; row++) {
        for (col = 0U; col < GUI32_CURSOR_W; col++) {
            uint32_t on = 0U;
            if (col == 0U || row == col) {
                on = 1U;
            }
            if (on) {
                (void)fb32_put_pixel(cursor_px + col, cursor_py + row, palette.accent);
            }
        }
    }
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
    if (gui32_fill(x, y, w, h, palette.client) != 0) {
        return -1;
    }
    if (gui32_fill(x, y, w, GUI32_TITLE_PX, palette.title) != 0) {
        return -1;
    }
    if (gui32_fill(x, y1 - GUI32_STATUS_PX, w, GUI32_STATUS_PX, palette.status) != 0) {
        return -1;
    }
    if (gui32_border(x, y, w, h, palette.frame) != 0) {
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

int gui32_blit_rect(uint32_t dx, uint32_t dy, uint32_t sx, uint32_t sy, uint32_t w, uint32_t h) {
    uint32_t dummy;
    if (!priv_ok()) {
        return -1;
    }
    if (!variant_span32_ok(dx, w) || !variant_span32_ok(dy, h) ||
        !variant_span32_ok(sx, w) || !variant_span32_ok(sy, h) ||
        !variant_mul32_ok(w, h, &dummy)) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    if (fb32_blit(dx, dy, sx, sy, w, h) != 0) {
        last_status = GUI32_STATUS_CLIP;
        return -1;
    }
    (void)gui32_dirty_mark(dx, dy, w, h);
    if (paint_count < 0xFFFFFFFFU) {
        paint_count = paint_count + 1U;
    }
    last_status = GUI32_STATUS_OK;
    return 0;
}

int gui32_set_theme(uint32_t theme) {
    if (!priv_ok()) {
        return -1;
    }
    if (theme > GUI32_THEME_HIGH) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    apply_theme(theme);
    last_status = GUI32_STATUS_OK;
    return 0;
}

int gui32_cursor_hide(void) {
    if (!priv_ok()) {
        return -1;
    }
    restore_cursor();
    cursor_on = 0U;
    last_status = GUI32_STATUS_OK;
    return 0;
}

int gui32_cursor_set(uint32_t x, uint32_t y) {
    if (!priv_ok()) {
        return -1;
    }
    if (x >= fb32_width() || y >= fb32_height()) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    restore_cursor();
    cursor_px = x;
    cursor_py = y;
    cursor_on = 1U;
    draw_cursor();
    (void)damage_rect(x, y, GUI32_CURSOR_W, GUI32_CURSOR_H);
    last_status = GUI32_STATUS_OK;
    return 0;
}

int gui32_cursor_move(uint32_t x, uint32_t y) {
    uint32_t ox = cursor_px;
    uint32_t oy = cursor_py;
    if (gui32_cursor_set(x, y) != 0) {
        return -1;
    }
    (void)damage_rect(ox, oy, GUI32_CURSOR_W, GUI32_CURSOR_H);
    return 0;
}

uint32_t gui32_cursor_x(void) {
    return cursor_px;
}

uint32_t gui32_cursor_y(void) {
    return cursor_py;
}

uint32_t gui32_cursor_visible(void) {
    return cursor_on;
}

int gui32_flush(void) {
    uint32_t i;
    uint32_t was;
    if (!priv_ok()) {
        return -1;
    }
    was = cursor_on;
    restore_cursor();
    for (i = 0U; i < dirty_count; i++) {
        (void)fb32_pixel_offset(dirty_list[i].x, dirty_list[i].y);
    }
    dirty_count = 0U;
    if (was) {
        cursor_on = 1U;
        draw_cursor();
    }
    if (frame_count < 0xFFFFFFFFU) {
        frame_count = frame_count + 1U;
    }
    last_status = GUI32_STATUS_OK;
    return 0;
}

const struct gui32_palette *ui32_palette(void) {
    return &palette;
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
            windows[i].minimized = 0U;
            windows[i].x = hit.x;
            windows[i].y = hit.y;
            windows[i].w = hit.w;
            windows[i].h = hit.h;
            windows[i].rest_x = hit.x;
            windows[i].rest_y = hit.y;
            windows[i].rest_w = hit.w;
            windows[i].rest_h = hit.h;
            if (z_top < 0xFFFFFFFFU) {
                z_top = z_top + 1U;
            }
            windows[i].z = z_top;
            window_count = window_count + 1U;
            (void)damage_rect(hit.x, hit.y, hit.w, hit.h);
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
    uint32_t h;
    if (!priv_ok()) {
        return -1;
    }
    if (id >= GUI32_WINDOW_MAX || windows[id].used == 0U) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    h = window_height(&windows[id]);
    if (windows[id].minimized) {
        if (gui32_fill(windows[id].x, windows[id].y, windows[id].w, h, palette.title) != 0) {
            return -1;
        }
        return gui32_border(windows[id].x, windows[id].y, windows[id].w, h, palette.accent);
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
    if (gui32_fill(bar_x, bar_y, bar_w, bar_h, palette.frame) != 0) {
        return -1;
    }
    if (fill_w > 0U && gui32_fill(bar_x, bar_y, fill_w, bar_h, palette.meter) != 0) {
        return -1;
    }
    last_status = GUI32_STATUS_OK;
    return 0;
}

int ui32_raise(uint32_t id) {
    if (!priv_ok()) {
        return -1;
    }
    if (id >= GUI32_WINDOW_MAX || windows[id].used == 0U) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    if (z_top < 0xFFFFFFFFU) {
        z_top = z_top + 1U;
    }
    windows[id].z = z_top;
    (void)damage_rect(windows[id].x, windows[id].y, windows[id].w, window_height(&windows[id]));
    return ui32_window_focus(id);
}

int ui32_cycle_focus(void) {
    uint32_t start;
    uint32_t i;
    uint32_t n;
    if (!priv_ok()) {
        return -1;
    }
    if (window_count == 0U) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    start = focus_id + 1U;
    for (n = 0U; n < GUI32_WINDOW_MAX; n++) {
        i = (start + n) % GUI32_WINDOW_MAX;
        if (windows[i].used) {
            return ui32_raise(i);
        }
    }
    last_status = GUI32_STATUS_RANGE;
    return -1;
}

uint32_t ui32_hit_test(uint32_t x, uint32_t y, uint32_t *out_id) {
    uint32_t best = GUI32_WINDOW_MAX;
    uint32_t best_z = 0U;
    uint32_t i;
    uint32_t found = 0U;
    if (out_id) {
        *out_id = GUI32_WINDOW_MAX;
    }
    for (i = 0U; i < GUI32_WINDOW_MAX; i++) {
        uint32_t x1;
        uint32_t y1;
        uint32_t h;
        if (windows[i].used == 0U) {
            continue;
        }
        h = window_height(&windows[i]);
        if (!rect_end(windows[i].x, windows[i].w, &x1) || !rect_end(windows[i].y, h, &y1)) {
            continue;
        }
        if (x < windows[i].x || y < windows[i].y || x >= x1 || y >= y1) {
            continue;
        }
        if (!found || windows[i].z >= best_z) {
            best = i;
            best_z = windows[i].z;
            found = 1U;
        }
    }
    if (!found) {
        return UI32_HIT_NONE;
    }
    if (out_id) {
        *out_id = best;
    }
    {
        uint32_t wx = windows[best].x;
        uint32_t wy = windows[best].y;
        uint32_t ww = windows[best].w;
        uint32_t close_x;
        uint32_t min_x;
        if (ww > GUI32_CHROME_PX) {
            close_x = wx + ww - GUI32_CHROME_PX;
        } else {
            close_x = wx;
        }
        if (ww > (GUI32_CHROME_PX * 2U)) {
            min_x = wx + ww - (GUI32_CHROME_PX * 2U);
        } else {
            min_x = wx;
        }
        if (y < wy + GUI32_TITLE_PX) {
            if (x >= close_x) {
                return UI32_HIT_CLOSE;
            }
            if (x >= min_x) {
                return UI32_HIT_MINIMIZE;
            }
            return UI32_HIT_TITLE;
        }
        if (windows[best].minimized) {
            return UI32_HIT_TITLE;
        }
        return UI32_HIT_CLIENT;
    }
}

int ui32_window_move(uint32_t id, uint32_t x, uint32_t y) {
    struct gui32_rect req;
    struct gui32_rect hit;
    if (!priv_ok()) {
        return -1;
    }
    if (id >= GUI32_WINDOW_MAX || windows[id].used == 0U) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    (void)damage_rect(windows[id].x, windows[id].y, windows[id].w, window_height(&windows[id]));
    req.x = x;
    req.y = y;
    req.w = windows[id].w;
    req.h = window_height(&windows[id]);
    if (!intersect_rect(req, surface_rect(), &hit)) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    windows[id].x = hit.x;
    windows[id].y = hit.y;
    (void)damage_rect(hit.x, hit.y, hit.w, hit.h);
    last_status = GUI32_STATUS_OK;
    return 0;
}

int ui32_window_resize(uint32_t id, uint32_t w, uint32_t h) {
    struct gui32_rect req;
    struct gui32_rect hit;
    if (!priv_ok()) {
        return -1;
    }
    if (id >= GUI32_WINDOW_MAX || windows[id].used == 0U ||
        w < 8U || h < (GUI32_TITLE_PX + GUI32_STATUS_PX + 4U)) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    (void)damage_rect(windows[id].x, windows[id].y, windows[id].w, window_height(&windows[id]));
    req.x = windows[id].x;
    req.y = windows[id].y;
    req.w = w;
    req.h = h;
    if (!intersect_rect(req, surface_rect(), &hit) || hit.w < 8U ||
        hit.h < (GUI32_TITLE_PX + GUI32_STATUS_PX + 4U)) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    windows[id].w = hit.w;
    windows[id].h = hit.h;
    windows[id].minimized = 0U;
    (void)damage_rect(hit.x, hit.y, hit.w, hit.h);
    last_status = GUI32_STATUS_OK;
    return 0;
}

int ui32_window_minimize(uint32_t id) {
    if (!priv_ok()) {
        return -1;
    }
    if (id >= GUI32_WINDOW_MAX || windows[id].used == 0U) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    (void)damage_rect(windows[id].x, windows[id].y, windows[id].w, window_height(&windows[id]));
    if (windows[id].minimized == 0U) {
        windows[id].rest_x = windows[id].x;
        windows[id].rest_y = windows[id].y;
        windows[id].rest_w = windows[id].w;
        windows[id].rest_h = windows[id].h;
        windows[id].minimized = 1U;
    } else {
        windows[id].x = windows[id].rest_x;
        windows[id].y = windows[id].rest_y;
        windows[id].w = windows[id].rest_w;
        windows[id].h = windows[id].rest_h;
        windows[id].minimized = 0U;
    }
    (void)damage_rect(windows[id].x, windows[id].y, windows[id].w, window_height(&windows[id]));
    last_status = GUI32_STATUS_OK;
    return 0;
}

int ui32_window_close(uint32_t id) {
    if (!priv_ok()) {
        return -1;
    }
    if (id >= GUI32_WINDOW_MAX || windows[id].used == 0U) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    (void)damage_rect(windows[id].x, windows[id].y, windows[id].w, window_height(&windows[id]));
    windows[id].used = 0U;
    windows[id].focused = 0U;
    if (window_count > 0U) {
        window_count = window_count - 1U;
    }
    if (focus_id == id) {
        uint32_t i;
        focus_id = 0U;
        for (i = 0U; i < GUI32_WINDOW_MAX; i++) {
            if (windows[i].used) {
                return ui32_raise(i);
            }
        }
    }
    last_status = GUI32_STATUS_OK;
    return 0;
}

int ui32_button(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t state) {
    uint32_t fill;
    if (!priv_ok()) {
        return -1;
    }
    if (state == UI32_BTN_DISABLED) {
        fill = palette.frame;
    } else if (state == UI32_BTN_ACTIVE) {
        fill = palette.active;
    } else if (state == UI32_BTN_HOVER) {
        fill = palette.hover;
    } else if (state == UI32_BTN_FOCUS) {
        fill = palette.accent;
    } else {
        fill = palette.button;
    }
    if (gui32_fill(x, y, w, h, fill) != 0) {
        return -1;
    }
    return gui32_border(x, y, w, h, state == UI32_BTN_FOCUS ? palette.accent : palette.frame);
}

int ui32_label(uint32_t x, uint32_t y) {
    uint32_t adv;
    uint32_t lead;
    uint32_t col;
    uint32_t row;
    if (!priv_ok()) {
        return -1;
    }
    adv = type32_char_adv();
    lead = type32_line_leading();
    if (adv == 0U) {
        adv = 1U;
    }
    if (lead == 0U) {
        lead = 1U;
    }
    col = x / adv;
    row = y / lead;
    return type32_plot_char(col, row, 0);
}

int ui32_divider(uint32_t x, uint32_t y, uint32_t length, uint32_t vertical) {
    if (!priv_ok()) {
        return -1;
    }
    if (length == 0U) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    if (vertical) {
        return gui32_fill(x, y, GUI32_BORDER_PX, length, palette.frame);
    }
    return gui32_fill(x, y, length, GUI32_BORDER_PX, palette.frame);
}

int ui32_scrollbar(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t orient, uint32_t value, uint32_t maximum) {
    uint32_t track;
    uint32_t thumb;
    uint32_t pos;
    uint32_t prod;
    if (!priv_ok()) {
        return -1;
    }
    if (w < 4U || h < 4U || value > maximum || maximum == 0U) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    if (gui32_fill(x, y, w, h, palette.status) != 0) {
        return -1;
    }
    if (orient == UI32_SCROLL_HORIZ) {
        track = w > 4U ? w - 4U : 1U;
    } else {
        track = h > 4U ? h - 4U : 1U;
    }
    thumb = track / 4U;
    if (thumb == 0U) {
        thumb = 1U;
    }
    if (!variant_mul32_ok(track - thumb, value, &prod)) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    pos = prod / maximum;
    if (orient == UI32_SCROLL_HORIZ) {
        return gui32_fill(x + 2U + pos, y + 1U, thumb, h > 2U ? h - 2U : 1U, palette.accent);
    }
    return gui32_fill(x + 1U, y + 2U + pos, w > 2U ? w - 2U : 1U, thumb, palette.accent);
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
    if (gui32_set_theme(GUI32_THEME_DARK) != 0 || ui32_palette() == 0) {
        return -1;
    }
    if (ui32_raise(0U) != 0 || ui32_hit_test(18U, 18U, 0) != UI32_HIT_TITLE) {
        return -1;
    }
    if (gui32_cursor_set(20U, 20U) != 0 || gui32_cursor_move(24U, 24U) != 0) {
        return -1;
    }
    if (gui32_cursor_hide() != 0 || gui32_cursor_visible() != 0U) {
        return -1;
    }
    if (gui32_blit_rect(40U, 40U, 16U, 16U, 8U, 8U) != 0) {
        return -1;
    }
    if (ui32_button(50U, 50U, 24U, 12U, UI32_BTN_NORMAL) != 0 ||
        ui32_divider(50U, 70U, 24U, 0U) != 0 ||
        ui32_scrollbar(80U, 40U, 8U, 40U, UI32_SCROLL_VERT, 2U, 10U) != 0) {
        return -1;
    }
    return 0;
}
