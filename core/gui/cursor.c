#include "cursor.h"
#include "surface.h"
#include "theme.h"
#include "../smp.h"
#include "../../drivers/gpu/framebuffer.h"

extern spinlock_t gpu_lock;

static uint64_t cursor_px;
static uint64_t cursor_py;
static uint64_t saved_px;
static uint64_t saved_py;
static uint32_t cursor_on;
static uint32_t cursor_saved;
static uint32_t cursor_under[GUI_CURSOR_CELLS];

void gui_cursor_reset(void) {
    cursor_px = 0ULL;
    cursor_py = 0ULL;
    saved_px = 0ULL;
    saved_py = 0ULL;
    cursor_on = 0U;
    cursor_saved = 0U;
}

void gui_cursor_restore_under(void) {
    uint32_t i;
    uint64_t row;
    uint64_t col;
    if (cursor_saved == 0U) {
        return;
    }
    i = 0U;
    spinlock_acquire(&gpu_lock);
    for (row = 0ULL; row < GUI_CURSOR_H; row++) {
        for (col = 0ULL; col < GUI_CURSOR_W; col++) {
            uint64_t x = saved_px + col;
            uint64_t y = saved_py + row;
            framebuffer_put_pixel(x, y, cursor_under[i]);
            i++;
        }
    }
    spinlock_release(&gpu_lock);
    cursor_saved = 0U;
}

void gui_cursor_draw_overlay(void) {
    uint32_t i;
    uint64_t row;
    uint64_t col;
    const struct gui_palette *pal;
    uint32_t accent;
    if (cursor_on == 0U) {
        return;
    }
    if (cursor_saved != 0U) {
        return;
    }
    pal = gui_palette();
    accent = pal ? pal->accent : GUI_COLOR_ACCENT;
    i = 0U;
    spinlock_acquire(&gpu_lock);
    for (row = 0ULL; row < GUI_CURSOR_H; row++) {
        for (col = 0ULL; col < GUI_CURSOR_W; col++) {
            uint64_t x = cursor_px + col;
            uint64_t y = cursor_py + row;
            cursor_under[i] = framebuffer_get_pixel(x, y);
            i++;
        }
    }
    saved_px = cursor_px;
    saved_py = cursor_py;
    cursor_saved = 1U;
    for (row = 0ULL; row < GUI_CURSOR_H; row++) {
        for (col = 0ULL; col < GUI_CURSOR_W; col++) {
            if (col == 0ULL || row == col) {
                framebuffer_put_pixel(cursor_px + col, cursor_py + row, accent);
            }
        }
    }
    spinlock_release(&gpu_lock);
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
