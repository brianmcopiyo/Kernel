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
    (void)compositor_clip_push(16ULL, 16ULL, 280ULL, 160ULL);
    (void)surface_fill(24ULL, 24ULL, 48ULL, 24ULL, GUI_COLOR_ACCENT);
    (void)surface_border(24ULL, 24ULL, 48ULL, 24ULL, GUI_COLOR_FRAME);
    (void)widget_window_open(40ULL, 40ULL, 200ULL, 110ULL);
    (void)widget_panel_draw(0U);
    (void)widget_meter(0U, 40U);
    (void)compositor_flush();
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
    shell_emit_raw_puts(" status=");
    shell_emit_raw_put_dec((unsigned long long)gui_status());
    shell_emit_raw_putc('\n');
    return 0;
}
