#include "window.h"
#include "widget.h"

void gui_window_reset(void) {
    widget_reset();
}

int gui_window_focus(uint32_t id) {
    return widget_focus_set(id);
}

int gui_window_raise(uint32_t id) {
    return widget_raise(id);
}

int gui_window_lower(uint32_t id) {
    return widget_lower(id);
}

int gui_window_cycle(void) {
    return widget_cycle_focus();
}

uint32_t gui_hit_test(uint64_t x, uint64_t y, uint32_t *out_id) {
    return widget_hit_test(x, y, out_id);
}

int gui_window_move(uint32_t id, uint64_t x, uint64_t y) {
    return widget_window_move(id, x, y);
}

int gui_window_resize(uint32_t id, uint64_t w, uint64_t h) {
    return widget_window_resize(id, w, h);
}

int gui_window_minimize(uint32_t id) {
    return widget_window_minimize(id);
}

int gui_window_toggle_max(uint32_t id) {
    return widget_window_toggle_max(id);
}

int gui_window_close(uint32_t id) {
    return widget_window_close(id);
}
