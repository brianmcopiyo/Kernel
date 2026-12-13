#include "cursor.h"
#include "surface.h"
#include "theme.h"
#include "../smp.h"
#include "../../drivers/gpu/framebuffer.h"

extern spinlock_t gpu_lock;

typedef struct {
    int32_t visible;
    int32_t saved_valid;
    int32_t saved_x;
    int32_t saved_y;
    uint32_t under[64];
} cursor_save_state_t;

static cursor_save_state_t g_cursor_save;
static uint64_t cursor_px;
static uint64_t cursor_py;
static uint64_t saved_px;
static uint64_t saved_py;
static uint32_t cursor_on;
static uint32_t cursor_saved;
static uint32_t cursor_under[GUI_CURSOR_CELLS];

static int32_t cur_clamp_i32(int32_t v, int32_t lo, int32_t hi) {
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

void gui_cursor_reset(void) {
    cursor_px = 0ULL;
    cursor_py = 0ULL;
    saved_px = 0ULL;
    saved_py = 0ULL;
    cursor_on = 0U;
    cursor_saved = 0U;
    g_cursor_save.visible = 0;
    g_cursor_save.saved_valid = 0;
    g_cursor_save.saved_x = 0;
    g_cursor_save.saved_y = 0;
}

void cursor_begin_paint(int32_t fb_w, int32_t fb_h) {
    int32_t r;
    int32_t c;
    if (!g_cursor_save.visible || !g_cursor_save.saved_valid) {
        g_cursor_save.saved_valid = 0;
        cursor_saved = 0U;
        return;
    }
    spinlock_acquire(&gpu_lock);
    for (r = 0; r < 8; r++) {
        int32_t py = g_cursor_save.saved_y + r;
        if (py < 0 || py >= fb_h) {
            continue;
        }
        for (c = 0; c < 8; c++) {
            int32_t px = g_cursor_save.saved_x + c;
            if (px < 0 || px >= fb_w) {
                continue;
            }
            framebuffer_put_pixel((uint64_t)px, (uint64_t)py, g_cursor_save.under[r * 8 + c]);
        }
    }
    spinlock_release(&gpu_lock);
    g_cursor_save.saved_valid = 0;
    cursor_saved = 0U;
}

void cursor_end_paint(int32_t x, int32_t y, int32_t fb_w, int32_t fb_h, uint32_t accent) {
    int32_t r;
    int32_t c;
    int32_t cx;
    int32_t cy;
    g_cursor_save.visible = 1;
    cx = cur_clamp_i32(x, 0, fb_w > 0 ? fb_w - 1 : 0);
    cy = cur_clamp_i32(y, 0, fb_h > 0 ? fb_h - 1 : 0);
    spinlock_acquire(&gpu_lock);
    for (r = 0; r < 8; r++) {
        int32_t py = cy + r;
        for (c = 0; c < 8; c++) {
            int32_t px = cx + c;
            if (px >= 0 && px < fb_w && py >= 0 && py < fb_h) {
                g_cursor_save.under[r * 8 + c] = framebuffer_get_pixel((uint64_t)px, (uint64_t)py);
            } else {
                g_cursor_save.under[r * 8 + c] = 0U;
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
            if (px < 0 || px >= fb_w) {
                continue;
            }
            if (c == 0 || r == c) {
                framebuffer_put_pixel((uint64_t)px, (uint64_t)py, accent);
            }
        }
    }
    spinlock_release(&gpu_lock);
    g_cursor_save.saved_x = cx;
    g_cursor_save.saved_y = cy;
    g_cursor_save.saved_valid = 1;
    cursor_px = (uint64_t)cx;
    cursor_py = (uint64_t)cy;
    saved_px = (uint64_t)cx;
    saved_py = (uint64_t)cy;
    cursor_on = 1U;
    cursor_saved = 1U;
    for (r = 0; r < 8; r++) {
        for (c = 0; c < 8; c++) {
            cursor_under[r * 8 + c] = g_cursor_save.under[r * 8 + c];
        }
    }
}

void gui_cursor_restore_under(void) {
    struct framebuffer_info fb = framebuffer_get_info();
    int32_t fw = fb.ready ? (int32_t)fb.width : 0;
    int32_t fh = fb.ready ? (int32_t)fb.height : 0;
    if (g_cursor_save.saved_valid) {
        cursor_begin_paint(fw, fh);
        return;
    }
    if (cursor_saved == 0U) {
        return;
    }
    g_cursor_save.visible = 1;
    g_cursor_save.saved_valid = 1;
    g_cursor_save.saved_x = (int32_t)saved_px;
    g_cursor_save.saved_y = (int32_t)saved_py;
    {
        uint32_t i;
        for (i = 0U; i < GUI_CURSOR_CELLS; i++) {
            g_cursor_save.under[i] = cursor_under[i];
        }
    }
    cursor_begin_paint(fw, fh);
}

void gui_cursor_draw_overlay(void) {
    struct framebuffer_info fb = framebuffer_get_info();
    const struct gui_palette *pal;
    uint32_t accent;
    int32_t fw;
    int32_t fh;
    if (cursor_on == 0U) {
        return;
    }
    if (g_cursor_save.saved_valid != 0 || cursor_saved != 0U) {
        return;
    }
    pal = gui_palette();
    accent = pal ? pal->accent : GUI_COLOR_ACCENT;
    fw = fb.ready ? (int32_t)fb.width : 0;
    fh = fb.ready ? (int32_t)fb.height : 0;
    cursor_end_paint((int32_t)cursor_px, (int32_t)cursor_py, fw, fh, accent);
}

int gui_cursor_hide(void) {
    gui_cursor_restore_under();
    cursor_on = 0U;
    gui_set_status(GUI_STATUS_OK);
    return 0;
}

int gui_cursor_set(uint64_t x, uint64_t y) {
    uint64_t sw;
    uint64_t sh;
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
    cursor_px = x;
    cursor_py = y;
    cursor_on = 1U;
    gui_cursor_draw_overlay();
    gui_set_status(GUI_STATUS_OK);
    return 0;
}

int gui_cursor_move(uint64_t x, uint64_t y) {
    uint64_t ox = cursor_px;
    uint64_t oy = cursor_py;
    if (cursor_on != 0U && ox == x && oy == y && cursor_saved != 0U) {
        gui_set_status(GUI_STATUS_OK);
        return 0;
    }
    if (gui_cursor_set(x, y) != 0) {
        return -1;
    }
    return 0;
}

uint64_t gui_cursor_x(void) {
    return cursor_px;
}

uint64_t gui_cursor_y(void) {
    return cursor_py;
}

uint32_t gui_cursor_visible(void) {
    return cursor_on;
}
