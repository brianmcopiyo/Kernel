#include "fill.h"
#include "span.h"

static libgui_occlude_fill_fn g_occlude_fill;
static int32_t g_fill_win = -1;
static int g_occlude_enabled;

void libgui_fill_set_occlude(libgui_occlude_fill_fn fn) {
    g_occlude_fill = fn;
}

void libgui_fill_set_win(int32_t win_id) {
    g_fill_win = win_id;
}

void libgui_fill_set_occlude_enabled(int enable) {
    g_occlude_enabled = enable ? 1 : 0;
}

void libgui_fill_clipped(int32_t rx, int32_t ry, int32_t rw, int32_t rh, int32_t dx, int32_t dy, int32_t dw, int32_t dh,
                         uint32_t color) {
    if (g_occlude_enabled && g_occlude_fill != 0) {
        g_occlude_fill(g_fill_win, rx, ry, rw, rh, dx, dy, dw, dh, color);
        return;
    }
    libgui_span_fill_clipped(rx, ry, rw, rh, dx, dy, dw, dh, color);
}
