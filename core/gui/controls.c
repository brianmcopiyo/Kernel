#include "widget_internal.h"

int widget_button(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint32_t state) {
    const struct gui_palette *pal = gui_palette();
    uint32_t fill;
    uint32_t border;
    if (pal == 0) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    if (state == GUI_BTN_DISABLED) {
        fill = pal->frame;
    } else if (state == GUI_BTN_ACTIVE) {
        fill = pal->active;
    } else if (state == GUI_BTN_HOVER) {
        fill = pal->hover;
    } else if (state == GUI_BTN_FOCUS) {
        fill = pal->accent;
    } else {
        fill = pal->button;
    }
    border = (state == GUI_BTN_FOCUS || state == GUI_BTN_ACTIVE) ? pal->accent : pal->frame;
    if (surface_fill(x, y, w, h, fill) != 0) {
        return -1;
    }
    return surface_border(x, y, w, h, border);
}

int widget_label(uint64_t x, uint64_t y, char glyph) {
    uint64_t gx;
    uint64_t gy;
    uint64_t adv;
    uint64_t lead;
    const struct gui_palette *pal = gui_palette();
    adv = textmetric_char_adv();
    lead = textmetric_line_leading();
    gx = snap_axis(x, adv == 0ULL ? 1ULL : adv);
    gy = snap_axis(y, lead == 0ULL ? 1ULL : lead);
    if (!surface_in_bounds(gx, gy)) {
        gui_set_status(GUI_STATUS_CLIP);
        return -1;
    }
    spinlock_acquire(&gpu_lock);
    font_draw_glyph(gx, gy, glyph, pal ? pal->text : GUI_COLOR_TEXT, pal ? pal->client : GUI_COLOR_CLIENT);
    spinlock_release(&gpu_lock);
    gui_set_status(GUI_STATUS_OK);
    return 0;
}

int widget_divider(uint64_t x, uint64_t y, uint64_t length, uint32_t vertical) {
    const struct gui_palette *pal = gui_palette();
    uint32_t color = pal ? pal->frame : GUI_COLOR_FRAME;
    if (length == 0ULL) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    if (vertical) {
        return surface_fill(x, y, GUI_BORDER_PX, length, color);
    }
    return surface_fill(x, y, length, GUI_BORDER_PX, color);
}

int widget_scrollbar(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint32_t orient, uint32_t value, uint32_t maximum) {
    const struct gui_palette *pal = gui_palette();
    uint64_t track;
    uint64_t thumb;
    uint64_t pos;
    if (w < 4ULL || h < 4ULL || value > maximum || maximum == 0U) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    if (surface_fill(x, y, w, h, pal ? pal->status : GUI_COLOR_STATUS) != 0) {
        return -1;
    }
    track = (orient == GUI_SCROLL_HORIZ) ? (w > 4ULL ? w - 4ULL : 1ULL) : (h > 4ULL ? h - 4ULL : 1ULL);
    thumb = track / 4ULL;
    if (thumb == 0ULL) {
        thumb = 1ULL;
    }
    if (thumb > track) {
        thumb = track;
    }
    pos = ((track - thumb) * (uint64_t)value) / (uint64_t)maximum;
    if (orient == GUI_SCROLL_HORIZ) {
        return surface_fill(x + 2ULL + pos, y + 1ULL, thumb, h > 2ULL ? h - 2ULL : 1ULL,
                            pal ? pal->accent : GUI_COLOR_ACCENT);
    }
    return surface_fill(x + 1ULL, y + 2ULL + pos, w > 2ULL ? w - 2ULL : 1ULL, thumb,
                        pal ? pal->accent : GUI_COLOR_ACCENT);
}

int widget_viewport(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint32_t scroll) {
    const struct gui_palette *pal = gui_palette();
    if (w < 12ULL || h < 12ULL) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    if (compositor_clip_push(x, y, w, h) != 0) {
        return -1;
    }
    if (surface_fill(x, y, w, h, pal ? pal->client : GUI_COLOR_CLIENT) != 0) {
        (void)compositor_clip_pop();
        return -1;
    }
    if (widget_scrollbar(x + w - 8ULL, y, 8ULL, h, GUI_SCROLL_VERT, scroll, 100U) != 0) {
        (void)compositor_clip_pop();
        return -1;
    }
    return compositor_clip_pop();
}

int widget_split(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint32_t orient, uint64_t split_at) {
    const struct gui_palette *pal = gui_palette();
    uint32_t color = pal ? pal->frame : GUI_COLOR_FRAME;
    if (orient == GUI_SPLIT_VERT) {
        if (split_at >= h) {
            gui_set_status(GUI_STATUS_RANGE);
            return -1;
        }
        return surface_fill(x, y + split_at, w, GUI_BORDER_PX, color);
    }
    if (split_at >= w) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    return surface_fill(x + split_at, y, GUI_BORDER_PX, h, color);
}
