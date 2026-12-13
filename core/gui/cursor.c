#include "cursor.h"
#include "surface.h"
#include "theme.h"
#include "../smp.h"
#include "../../drivers/gpu/framebuffer.h"

extern spinlock_t gpu_lock;

typedef struct {
    int32_t x;
    int32_t y;
    int32_t visible;
    int32_t saved;
    int32_t sx;
    int32_t sy;
    uint32_t under[64];
} pointer_overlay_t;

static pointer_overlay_t g_ptr_overlay = {0, 0, 1, 0, 0, 0, {0}};

static int32_t clamp_coord(int32_t v, int32_t lo, int32_t hi) {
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

void pointer_overlay_hide_before_paint(int32_t fb_w, int32_t fb_h) {
    int32_t r;
    int32_t c;
    if (!g_ptr_overlay.visible || !g_ptr_overlay.saved) {
        g_ptr_overlay.saved = 0;
        return;
    }
    spinlock_acquire(&gpu_lock);
    for (r = 0; r < 8; r++) {
        int32_t py = g_ptr_overlay.sy + r;
        if (py < 0 || py >= fb_h) {
            continue;
        }
        for (c = 0; c < 8; c++) {
            int32_t px = g_ptr_overlay.sx + c;
            if (px >= 0 && px < fb_w) {
                framebuffer_put_pixel((uint64_t)px, (uint64_t)py, g_ptr_overlay.under[r * 8 + c]);
            }
        }
    }
    spinlock_release(&gpu_lock);
    g_ptr_overlay.saved = 0;
}

void pointer_overlay_show_after_paint(int32_t x, int32_t y, int32_t fb_w, int32_t fb_h, uint32_t fg) {
    int32_t r;
    int32_t c;
    int32_t cx;
    int32_t cy;
    if (!g_ptr_overlay.visible || fb_w <= 0 || fb_h <= 0) {
        g_ptr_overlay.saved = 0;
        return;
    }
    cx = clamp_coord(x, 0, fb_w - 1);
    cy = clamp_coord(y, 0, fb_h - 1);
    g_ptr_overlay.x = cx;
    g_ptr_overlay.y = cy;
    g_ptr_overlay.sx = cx;
    g_ptr_overlay.sy = cy;
    spinlock_acquire(&gpu_lock);
    for (r = 0; r < 8; r++) {
        int32_t py = cy + r;
        for (c = 0; c < 8; c++) {
            int32_t px = cx + c;
            if (px >= 0 && px < fb_w && py >= 0 && py < fb_h) {
                g_ptr_overlay.under[r * 8 + c] = framebuffer_get_pixel((uint64_t)px, (uint64_t)py);
            } else {
                g_ptr_overlay.under[r * 8 + c] = 0U;
            }
        }
    }
    for (r = 0; r < 8; r++) {
        int32_t py = cy + r;
        if (py < 0 || py >= fb_h) {
            continue;
        }
        for (c = 0; c < 8; c++) {
            int32_t px = cx + c;
            if (px >= 0 && px < fb_w && (c == 0 || r == c)) {
                framebuffer_put_pixel((uint64_t)px, (uint64_t)py, fg);
            }
        }
    }
    spinlock_release(&gpu_lock);
    g_ptr_overlay.saved = 1;
}

int pointer_overlay_saved(void) {
    return g_ptr_overlay.saved;
}

void gui_cursor_reset(void) {
    g_ptr_overlay.x = 0;
    g_ptr_overlay.y = 0;
    g_ptr_overlay.visible = 0;
    g_ptr_overlay.saved = 0;
    g_ptr_overlay.sx = 0;
    g_ptr_overlay.sy = 0;
}

void cursor_begin_paint(int32_t fb_w, int32_t fb_h) {
    pointer_overlay_hide_before_paint(fb_w, fb_h);
}

void cursor_end_paint(int32_t x, int32_t y, int32_t fb_w, int32_t fb_h, uint32_t accent) {
    g_ptr_overlay.visible = 1;
    pointer_overlay_show_after_paint(x, y, fb_w, fb_h, accent);
}

void gui_cursor_restore_under(void) {
    struct framebuffer_info fb = framebuffer_get_info();
    pointer_overlay_hide_before_paint(fb.ready ? (int32_t)fb.width : 0, fb.ready ? (int32_t)fb.height : 0);
}

void gui_cursor_draw_overlay(void) {
    struct framebuffer_info fb = framebuffer_get_info();
    const struct gui_palette *pal;
    if (!g_ptr_overlay.visible || g_ptr_overlay.saved) {
        return;
    }
    pal = gui_palette();
    pointer_overlay_show_after_paint(g_ptr_overlay.x, g_ptr_overlay.y, fb.ready ? (int32_t)fb.width : 0,
                                     fb.ready ? (int32_t)fb.height : 0, pal ? pal->accent : GUI_COLOR_ACCENT);
}

int gui_cursor_hide(void) {
    gui_cursor_restore_under();
    g_ptr_overlay.visible = 0;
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
    g_ptr_overlay.visible = 1;
    g_ptr_overlay.x = (int32_t)x;
    g_ptr_overlay.y = (int32_t)y;
    pal = gui_palette();
    pointer_overlay_show_after_paint((int32_t)x, (int32_t)y, (int32_t)sw, (int32_t)sh,
                                     pal ? pal->accent : GUI_COLOR_ACCENT);
    gui_set_status(GUI_STATUS_OK);
    return 0;
}

int gui_cursor_move(uint64_t x, uint64_t y) {
    if (g_ptr_overlay.visible && g_ptr_overlay.saved && (uint64_t)g_ptr_overlay.x == x &&
        (uint64_t)g_ptr_overlay.y == y) {
        gui_set_status(GUI_STATUS_OK);
        return 0;
    }
    return gui_cursor_set(x, y);
}

uint64_t gui_cursor_x(void) {
    return (uint64_t)g_ptr_overlay.x;
}

uint64_t gui_cursor_y(void) {
    return (uint64_t)g_ptr_overlay.y;
}

uint32_t gui_cursor_visible(void) {
    return g_ptr_overlay.visible ? 1U : 0U;
}
