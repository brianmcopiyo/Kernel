#include "internal.h"

static void gui32_fill_hit_u32(struct gui32_rect hit, uint32_t color) {
    struct framebuffer_info fb;
    fb32_rect_t rect;
    uint32_t pitch_pixels;
    fb = framebuffer_get_info();
    if (!fb.ready || !fb.address || fb.bpp != 32 || fb.pitch < 4ULL) {
        framebuffer_fill_rect((uint64_t)hit.x, (uint64_t)hit.y, (uint64_t)hit.w, (uint64_t)hit.h, color);
        return;
    }
    pitch_pixels = (uint32_t)(fb.pitch / 4ULL);
    if (pitch_pixels == 0U) {
        framebuffer_fill_rect((uint64_t)hit.x, (uint64_t)hit.y, (uint64_t)hit.w, (uint64_t)hit.h, color);
        return;
    }
    rect.x = hit.x;
    rect.y = hit.y;
    rect.w = hit.w;
    rect.h = hit.h;
    rect.color = color;
    fb32_fill_rect_u32(fb.address, pitch_pixels, (uint32_t)fb.width, (uint32_t)fb.height, rect);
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
    if (damage_clip != 0U && damage_full == 0U && dirty_count > 0U) {
        uint32_t i;
        uint32_t any = 0U;
        struct gui32_rect slice;
        for (i = 0U; i < dirty_count; i++) {
            if (intersect_rect(hit, dirty_list[i], &slice)) {
                (void)fb32_fill(slice.x, slice.y, slice.w, slice.h, color);
                gui32_fill_hit_u32(slice, color);
                any = 1U;
            }
        }
        if (any == 0U) {
            last_status = GUI32_STATUS_CLIP;
            return -1;
        }
        if (paint_count < 0xFFFFFFFFU) {
            paint_count = paint_count + 1U;
        }
        last_status = GUI32_STATUS_OK;
        return 0;
    }
    if (fb32_fill(hit.x, hit.y, hit.w, hit.h, color) != 0) {
        last_status = GUI32_STATUS_CLIP;
        return -1;
    }
    gui32_fill_hit_u32(hit, color);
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
    damage_clear();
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
