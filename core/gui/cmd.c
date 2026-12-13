#include "surface.h"
#include "widget.h"
#include "../shell.h"
#include <stddef.h>

static int text_equal(const char *a, const char *b) {
    size_t i = 0;
    if (a == 0 || b == 0) {
        return 0;
    }
    while (a[i] && b[i]) {
        if (a[i] != b[i]) {
            return 0;
        }
        i++;
    }
    return a[i] == b[i];
}

int gui_execute_command(const char *line) {
    uint64_t pitch;
    uint64_t bpp;
    if (!text_equal(line, "gui")) {
        return -1;
    }
    gui_init();
    (void)gui_set_theme(GUI_THEME_DARK);
    (void)compositor_clip_push(16ULL, 16ULL, 280ULL, 160ULL);
    (void)surface_fill(24ULL, 24ULL, 48ULL, 24ULL, GUI_COLOR_ACCENT);
    (void)surface_border(24ULL, 24ULL, 48ULL, 24ULL, GUI_COLOR_FRAME);
    (void)surface_blit(32ULL, 32ULL, 24ULL, 24ULL, 8ULL, 8ULL);
    (void)widget_window_open(40ULL, 40ULL, 200ULL, 110ULL);
    (void)widget_window_open(64ULL, 48ULL, 160ULL, 90ULL);
    (void)gui_window_raise(0U);
    (void)widget_panel_draw(0U);
    (void)widget_meter(0U, 40U);
    (void)widget_button(48ULL, 58ULL, 36ULL, 14ULL, GUI_BTN_FOCUS);
    (void)widget_label(48ULL, 58ULL, 'G');
    (void)widget_divider(48ULL, 76ULL, 48ULL, 0U);
    (void)widget_scrollbar(220ULL, 58ULL, 8ULL, 48ULL, GUI_SCROLL_VERT, 4U, 10U);
    (void)widget_viewport(48ULL, 80ULL, 64ULL, 32ULL, 20U);
    (void)widget_split(40ULL, 40ULL, 200ULL, 110ULL, GUI_SPLIT_HORIZ, 100ULL);
    (void)gui_cursor_set(50ULL, 50ULL);
    (void)gui_cursor_move(52ULL, 52ULL);
    (void)compositor_flush();
    (void)gui_cursor_hide();
    (void)compositor_clip_pop();
    surface_extent(0, 0, &pitch, &bpp);
    (void)bpp;
    shell_emit_raw_puts("gui dirty=");
    shell_emit_raw_put_dec((unsigned long long)compositor_dirty_count());
    shell_emit_raw_puts(" frames=");
    shell_emit_raw_put_dec((unsigned long long)compositor_frames());
    shell_emit_raw_puts(" paints=");
    shell_emit_raw_put_dec((unsigned long long)gui_paints());
    shell_emit_raw_puts(" windows=");
    shell_emit_raw_put_dec((unsigned long long)widget_window_count());
    shell_emit_raw_puts(" focus=");
    shell_emit_raw_put_dec((unsigned long long)widget_focus());
    shell_emit_raw_puts(" clip=");
    shell_emit_raw_put_dec((unsigned long long)compositor_clip_depth());
    shell_emit_raw_puts(" pitch=");
    shell_emit_raw_put_dec((unsigned long long)pitch);
    shell_emit_raw_puts(" off=");
    shell_emit_raw_put_dec((unsigned long long)surface_pixel_offset(24ULL, 24ULL));
    shell_emit_raw_puts(" theme=");
    shell_emit_raw_put_dec((unsigned long long)gui_theme());
    shell_emit_raw_puts(" cursor=");
    shell_emit_raw_put_dec((unsigned long long)gui_cursor_visible());
    shell_emit_raw_puts(" hit=");
    shell_emit_raw_put_dec((unsigned long long)gui_hit_test(42ULL, 42ULL, 0));
    shell_emit_raw_puts(" status=");
    shell_emit_raw_put_dec((unsigned long long)gui_status());
    shell_emit_raw_putc('\n');
    return 0;
}
