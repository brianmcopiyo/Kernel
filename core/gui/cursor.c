#include "cursor.h"
#include "surface.h"
#include "theme.h"
#include "../smp.h"
#include "../../drivers/gpu/framebuffer.h"

extern spinlock_t gpu_lock;

typedef struct {
    int32_t visible;
    int32_t valid;
    int32_t x;
    int32_t y;
    uint32_t under[64];
} cursor_overlay_t;

static cursor_overlay_t g_cur = {1, 0, 0, 0, {0}};
static uint32_t g_cursor_accent = GUI_COLOR_ACCENT;

void cursor_set_accent_color(uint32_t color) {
    g_cursor_accent = color;
}

uint32_t cursor_accent_color(void) {
    return g_cursor_accent;
}

static int32_t i32_clamp_val(int32_t v, int32_t lo, int32_t hi) {
    if (hi < lo) {
        return lo;
    }
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

void cursor_restore_before_draw(int32_t fb_w, int32_t fb_h) {
    int32_t r;
    int32_t c;
    if (!g_cur.visible || !g_cur.valid) {
        g_cur.valid = 0;
        return;
    }
    spinlock_acquire(&gpu_lock);
    for (r = 0; r < 8; r++) {
        int32_t py = g_cur.y + r;
        if (py < 0 || py >= fb_h) {
            continue;
        }
        for (c = 0; c < 8; c++) {
            int32_t px = g_cur.x + c;
            if (px >= 0 && px < fb_w) {
                framebuffer_put_pixel((uint64_t)px, (uint64_t)py, g_cur.under[r * 8 + c]);
            }
        }
    }
    spinlock_release(&gpu_lock);
    g_cur.valid = 0;
}

void cursor_save_and_draw(int32_t px, int32_t py, int32_t fb_w, int32_t fb_h, uint32_t color) {
    int32_t r;
    int32_t c;
    int32_t cx;
    int32_t cy;
    if (!g_cur.visible || fb_w <= 0 || fb_h <= 0) {
        g_cur.valid = 0;
        return;
    }
    cx = i32_clamp_val(px, 0, fb_w - 1);
    cy = i32_clamp_val(py, 0, fb_h - 1);
    spinlock_acquire(&gpu_lock);
    for (r = 0; r < 8; r++) {
        int32_t sy = cy + r;
        for (c = 0; c < 8; c++) {
            int32_t sx = cx + c;
            if (sx >= 0 && sx < fb_w && sy >= 0 && sy < fb_h) {
                g_cur.under[r * 8 + c] = framebuffer_get_pixel((uint64_t)sx, (uint64_t)sy);
            } else {
                g_cur.under[r * 8 + c] = 0U;
            }
        }
    }
    for (r = 0; r < 8; r++) {
        int32_t sy = cy + r;
        if (sy < 0 || sy >= fb_h) {
            continue;
        }
        for (c = 0; c < 8; c++) {
            int32_t sx = cx + c;
            if (sx >= 0 && sx < fb_w && (c == 0 || r == c)) {
                framebuffer_put_pixel((uint64_t)sx, (uint64_t)sy, color);
            }
        }
    }
    spinlock_release(&gpu_lock);
    g_cur.x = cx;
    g_cur.y = cy;
    g_cur.valid = 1;
}

void pointer_overlay_hide_before_paint(int32_t fb_w, int32_t fb_h) {
    cursor_restore_before_draw(fb_w, fb_h);
}

void pointer_overlay_show_after_paint(int32_t x, int32_t y, int32_t fb_w, int32_t fb_h, uint32_t fg) {
    cursor_save_and_draw(x, y, fb_w, fb_h, fg);
}

int pointer_overlay_saved(void) {
    return g_cur.valid;
}

void gui_cursor_reset(void) {
    g_cur.x = 0;
    g_cur.y = 0;
    g_cur.visible = 0;
    g_cur.valid = 0;
}

void cursor_begin_paint(int32_t fb_w, int32_t fb_h) {
    cursor_restore_before_draw(fb_w, fb_h);
}

void cursor_ensure_visible(void) {
    g_cur.visible = 1;
}

void cursor_end_paint(int32_t x, int32_t y, int32_t fb_w, int32_t fb_h, uint32_t accent) {
    g_cur.visible = 1;
    cursor_save_and_draw(x, y, fb_w, fb_h, accent);
}

void gui_cursor_restore_under(void) {
    struct framebuffer_info fb = framebuffer_get_info();
    cursor_restore_before_draw(fb.ready ? (int32_t)fb.width : 0, fb.ready ? (int32_t)fb.height : 0);
}

void gui_cursor_draw_overlay(void) {
    struct framebuffer_info fb = framebuffer_get_info();
    const struct gui_palette *pal;
    if (!g_cur.visible || g_cur.valid) {
        return;
    }
    pal = gui_palette();
    cursor_save_and_draw(g_cur.x, g_cur.y, fb.ready ? (int32_t)fb.width : 0, fb.ready ? (int32_t)fb.height : 0,
                         pal ? pal->accent : GUI_COLOR_ACCENT);
}

int gui_cursor_hide(void) {
    gui_cursor_restore_under();
    g_cur.visible = 0;
    gui_set_status(GUI_STATUS_OK);
    return 0;
}

int gui_cursor_set(uint64_t x, uint64_t y) {
    uint64_t sw;
    uint64_t sh;
    const struct gui_palette *pal;
    surface_extent(&sw, &sh, 0, 0);
    if (sw == 0ULL || sh == 0ULL) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    if (x >= sw) {
        x = sw - 1ULL;
    }
    if (y >= sh) {
        y = sh - 1ULL;
    }
    gui_cursor_restore_under();
    g_cur.visible = 1;
    g_cur.x = (int32_t)x;
    g_cur.y = (int32_t)y;
    pal = gui_palette();
    cursor_save_and_draw((int32_t)x, (int32_t)y, (int32_t)sw, (int32_t)sh, pal ? pal->accent : GUI_COLOR_ACCENT);
    gui_set_status(GUI_STATUS_OK);
    return 0;
}

int gui_cursor_move(uint64_t x, uint64_t y) {
    if (g_cur.visible && g_cur.valid && (uint64_t)g_cur.x == x && (uint64_t)g_cur.y == y) {
        gui_set_status(GUI_STATUS_OK);
        return 0;
    }
    return gui_cursor_set(x, y);
}

uint64_t gui_cursor_x(void) {
    return (uint64_t)g_cur.x;
}

uint64_t gui_cursor_y(void) {
    return (uint64_t)g_cur.y;
}

uint32_t gui_cursor_visible(void) {
    return g_cur.visible ? 1U : 0U;
}
