#include "gui.h"
#include "gui/surface.h"
#include "gui/widget.h"
#include "gui/theme.h"
#include "gui/cursor.h"
#include "gui/window.h"
#include "gui/kernel_api.h"
#include "textmetric.h"
#include "../drivers/gpu/font.h"

void gui_init(void) {
    gui_kernel_api_init();
    compositor_reset();
    gui_theme_reset();
    widget_reset();
    gui_cursor_reset();
}

int gui_self_test(void) {
    uint64_t off;
    uint64_t pitch;
    uint64_t bpp;
    gui_init();
    if (compositor_clip_push(8ULL, 8ULL, 96ULL, 64ULL) != 0 || compositor_clip_depth() != 1U) {
        return -1;
    }
    if (surface_fill(12ULL, 12ULL, 16ULL, 16ULL, GUI_COLOR_ACCENT) != 0 || compositor_dirty_count() == 0U) {
        return -1;
    }
    if (surface_fill(0ULL, 0ULL, 4ULL, 4ULL, 0U) == 0) {
        return -1;
    }
    if (surface_in_bounds(0ULL, 0ULL) || !surface_in_bounds(12ULL, 12ULL)) {
        return -1;
    }
    surface_extent(0, 0, &pitch, &bpp);
    off = surface_pixel_offset(12ULL, 12ULL);
    if (off != font_scanline_offset(12ULL, 12ULL, pitch, bpp)) {
        return -1;
    }
    if (compositor_clip_pop() != 0) {
        return -1;
    }
    if (widget_window_open(24ULL, 24ULL, 160ULL, 96ULL) != 0 || widget_panel_draw(0U) != 0) {
        return -1;
    }
    if (widget_meter(0U, 40U) != 0 || compositor_flush() != 0 || compositor_dirty_count() != 0U) {
        return -1;
    }
    if (compositor_frames() == 0U || gui_paints() == 0U || textmetric_char_adv() == 0ULL) {
        return -1;
    }
    if (gui_set_theme(GUI_THEME_DARK) != 0 || gui_palette() == 0) {
        return -1;
    }
    if (gui_window_raise(0U) != 0 || gui_hit_test(26ULL, 26ULL, 0) != GUI_HIT_TITLE) {
        return -1;
    }
    if (gui_cursor_set(30ULL, 30ULL) != 0 || gui_cursor_move(32ULL, 32ULL) != 0) {
        return -1;
    }
    if (gui_cursor_hide() != 0 || gui_cursor_visible() != 0U) {
        return -1;
    }
    if (surface_blit(40ULL, 40ULL, 12ULL, 12ULL, 8ULL, 8ULL) != 0) {
        return -1;
    }
    if (widget_button(50ULL, 50ULL, 24ULL, 12ULL, GUI_BTN_FOCUS) != 0 ||
        widget_scrollbar(80ULL, 40ULL, 8ULL, 40ULL, GUI_SCROLL_VERT, 2U, 10U) != 0 ||
        widget_viewport(24ULL, 48ULL, 40ULL, 24ULL, 10U) != 0) {
        return -1;
    }
    if (compositor_present() != 0) {
        return -1;
    }
    return 0;
}
