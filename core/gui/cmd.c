#include "surface.h"
#include "widget.h"
#include "../gui.h"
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

static int text_starts(const char *text, const char *prefix) {
    size_t i = 0;
    if (text == 0 || prefix == 0) {
        return 0;
    }
    while (prefix[i] != '\0') {
        if (text[i] != prefix[i]) {
            return 0;
        }
        i++;
    }
    return 1;
}

static const char *skip_space(const char *s) {
    if (!s) {
        return s;
    }
    while (*s == ' ') {
        s++;
    }
    return s;
}

static int parse_u32(const char *s, uint32_t *out) {
    uint32_t v = 0U;
    int digits = 0;
    if (!s || !out) {
        return -1;
    }
    while (*s >= '0' && *s <= '9') {
        v = (v * 10U) + (uint32_t)(*s - '0');
        s++;
        digits = 1;
    }
    if (!digits) {
        return -1;
    }
    *out = v;
    return 0;
}

static void emit_gui_diag(uint64_t pitch) {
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
}

static int run_gui_diag(void) {
    uint64_t pitch;
    uint64_t bpp;
    int was = gui_desktop_active();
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
    emit_gui_diag(pitch);
    if (was) {
        (void)gui_desktop_start();
    }
    return 0;
}

int gui_execute_command(const char *line) {
    const char *rest;
    uint32_t id;
    if (text_equal(line, "gui")) {
        return run_gui_diag();
    }
    if (!text_starts(line, "gui ")) {
        return -1;
    }
    rest = skip_space(line + 4);
    if (text_equal(rest, "desktop") || text_equal(rest, "demo")) {
        if (gui_desktop_start() != 0) {
            shell_emit_raw_puts("gui desktop unavailable\n");
            return -1;
        }
        shell_emit_raw_puts("gui desktop active\n");
        return 0;
    }
    if (text_starts(rest, "theme ")) {
        rest = skip_space(rest + 6);
        if (text_equal(rest, "dark")) {
            (void)gui_desktop_theme_set(GUI_THEME_DARK);
        } else if (text_equal(rest, "light")) {
            (void)gui_desktop_theme_set(GUI_THEME_LIGHT);
        } else if (text_equal(rest, "contrast")) {
            (void)gui_desktop_theme_set(GUI_THEME_HIGH);
        } else {
            shell_emit_raw_puts("gui theme dark|light|contrast\n");
            return -1;
        }
        shell_emit_raw_puts("gui theme=");
        shell_emit_raw_put_dec((unsigned long long)gui_theme());
        shell_emit_raw_putc('\n');
        return 0;
    }
    if (text_starts(rest, "open ")) {
        rest = skip_space(rest + 5);
        if (gui_desktop_open(rest) != 0) {
            shell_emit_raw_puts("gui open term|sysmon|about\n");
            return -1;
        }
        shell_emit_raw_puts("gui open ok\n");
        return 0;
    }
    if (text_starts(rest, "focus ")) {
        rest = skip_space(rest + 6);
        if (parse_u32(rest, &id) != 0 || gui_desktop_focus(id) != 0) {
            shell_emit_raw_puts("gui focus <id>\n");
            return -1;
        }
        shell_emit_raw_puts("gui focus=");
        shell_emit_raw_put_dec((unsigned long long)widget_focus());
        shell_emit_raw_putc('\n');
        return 0;
    }
    return -1;
}
