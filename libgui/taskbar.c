#include "taskbar.h"
#include "fill.h"
#include "palette.h"

void libgui_taskbar_store_theme_colors(uint32_t bg, uint32_t border, uint32_t active, uint32_t inactive,
                                       uint32_t text) {
    libgui_palette_store_dock(bg, border, active, inactive, text);
}

void libgui_taskbar_set_occlude(int enable) {
    libgui_fill_set_occlude_enabled(enable);
    if (enable) {
        libgui_fill_set_win(-1);
    }
}

void libgui_taskbar_layout(libgui_taskbar_t *bar, int32_t screen_w, int32_t screen_h, int32_t bar_h, int32_t margin_x,
                           int32_t margin_bottom) {
    int32_t w;
    uint32_t bg;
    uint32_t border;
    uint32_t active;
    uint32_t inactive;
    uint32_t text;
    if (bar == 0) {
        return;
    }
    w = screen_w - margin_x * 2;
    if (w < 240) {
        w = screen_w;
        margin_x = 0;
    }
    bar->x = margin_x;
    bar->w = w;
    bar->h = bar_h > 0 ? bar_h : 36;
    bar->y = screen_h - bar->h - margin_bottom;
    if (bar->y < 0) {
        bar->y = 0;
    }
    if (libgui_palette_dock_ready()) {
        libgui_palette_dock_colors(&bg, &border, &active, &inactive, &text);
        bar->bg_color = bg;
        bar->border_color = border;
        bar->active_color = active;
        bar->inactive_color = inactive;
        bar->text_color = text;
    } else {
        bar->bg_color = 0x111827U;
        bar->border_color = 0x334155U;
        bar->active_color = 0xd97706U;
        bar->inactive_color = 0x1e293bU;
        bar->text_color = 0xf8fafcU;
    }
    if (bar->item_count <= 0) {
        bar->item_count = 0;
    }
}

void libgui_taskbar_set_items(libgui_taskbar_t *bar, const int32_t *widths, int32_t count) {
    int32_t i;
    int32_t py;
    int32_t ph;
    int32_t cx;
    int32_t gap;
    libgui_rect_t bounds;
    if (bar == 0 || widths == 0 || count <= 0) {
        if (bar != 0) {
            bar->item_count = 0;
        }
        return;
    }
    if (count > LIBGUI_TASKBAR_ITEM_MAX) {
        count = LIBGUI_TASKBAR_ITEM_MAX;
    }
    py = bar->y + 6;
    ph = bar->h - 12 > 10 ? bar->h - 12 : 10;
    cx = bar->x + 12;
    gap = 12;
    bounds.x = bar->x;
    bounds.y = bar->y;
    bounds.w = bar->w;
    bounds.h = bar->h;
    bar->item_count = count;
    for (i = 0; i < count; i++) {
        int32_t use_gap = (i + 1 == count) ? 14 : gap;
        bar->items[i].box = libgui_button_layout_next(&cx, py, widths[i], ph, use_gap, bounds, 8);
        bar->items[i].fill_color = bar->inactive_color;
        bar->items[i].border_color = bar->border_color;
        bar->items[i].active = 0;
    }
}

void libgui_taskbar_set_active(libgui_taskbar_t *bar, int32_t active_index) {
    int32_t i;
    if (bar == 0) {
        return;
    }
    for (i = 0; i < bar->item_count; i++) {
        bar->items[i].active = (i == active_index) ? 1 : 0;
        bar->items[i].fill_color = bar->items[i].active ? bar->active_color : bar->inactive_color;
        bar->items[i].border_color = bar->border_color;
    }
}

void libgui_taskbar_set_palette(libgui_taskbar_t *bar, uint32_t bg, uint32_t border, uint32_t active, uint32_t inactive,
                                uint32_t text) {
    int32_t i;
    if (bar == 0) {
        return;
    }
    bar->bg_color = bg;
    bar->border_color = border;
    bar->active_color = active;
    bar->inactive_color = inactive;
    bar->text_color = text;
    for (i = 0; i < bar->item_count; i++) {
        bar->items[i].fill_color = bar->items[i].active ? bar->active_color : bar->inactive_color;
        bar->items[i].border_color = bar->border_color;
    }
}

void libgui_taskbar_paint_chrome(const libgui_taskbar_t *bar, int32_t dx, int32_t dy, int32_t dw, int32_t dh) {
    if (bar == 0 || bar->w <= 0 || bar->h <= 0 || dw <= 0 || dh <= 0) {
        return;
    }
    libgui_fill_clipped(bar->x, bar->y, bar->w, bar->h, dx, dy, dw, dh, bar->bg_color);
    libgui_fill_clipped(bar->x, bar->y, bar->w, 1, dx, dy, dw, dh, bar->border_color);
    libgui_fill_clipped(bar->x, bar->y + bar->h - 1, bar->w, 1, dx, dy, dw, dh, bar->border_color);
    libgui_fill_clipped(bar->x, bar->y, 1, bar->h, dx, dy, dw, dh, bar->border_color);
    libgui_fill_clipped(bar->x + bar->w - 1, bar->y, 1, bar->h, dx, dy, dw, dh, bar->border_color);
}

void libgui_taskbar_paint_items(const libgui_taskbar_t *bar, int32_t dx, int32_t dy, int32_t dw, int32_t dh) {
    int32_t i;
    if (bar == 0) {
        return;
    }
    for (i = 0; i < bar->item_count; i++) {
        libgui_button_paint(&bar->items[i], dx, dy, dw, dh);
    }
}

void libgui_taskbar_paint_damaged(const libgui_taskbar_t *bar, int32_t dx, int32_t dy, int32_t dw, int32_t dh,
                                  int32_t active_index) {
    libgui_taskbar_t local;
    if (bar == 0 || bar->w <= 0 || bar->h <= 0 || dw <= 0 || dh <= 0) {
        return;
    }
    local = *bar;
    libgui_taskbar_set_active(&local, active_index);
    libgui_taskbar_paint_chrome(&local, dx, dy, dw, dh);
    libgui_taskbar_paint_items(&local, dx, dy, dw, dh);
}

int libgui_taskbar_hit(const libgui_taskbar_t *bar, int32_t px, int32_t py) {
    int32_t i;
    if (bar == 0) {
        return LIBGUI_TASKBAR_HIT_NONE;
    }
    if (px < bar->x || py < bar->y || px >= bar->x + bar->w || py >= bar->y + bar->h) {
        return LIBGUI_TASKBAR_HIT_NONE;
    }
    for (i = 0; i < bar->item_count; i++) {
        if (libgui_button_hit(&bar->items[i], px, py)) {
            return i;
        }
    }
    return LIBGUI_TASKBAR_HIT_BAR;
}

libgui_rect_t libgui_taskbar_item_box(const libgui_taskbar_t *bar, int32_t index) {
    libgui_rect_t empty;
    empty.x = 0;
    empty.y = 0;
    empty.w = 0;
    empty.h = 0;
    if (bar == 0 || index < 0 || index >= bar->item_count) {
        return empty;
    }
    return bar->items[index].box;
}
