#include "cursor.h"
#include "surface.h"
#include "theme.h"
#include "../smp.h"
#include "../../drivers/gpu/framebuffer.h"

extern spinlock_t gpu_lock;

static uint64_t cursor_px;
static uint64_t cursor_py;
static uint32_t cursor_on;
static uint32_t cursor_saved;
static uint32_t cursor_under[GUI_CURSOR_CELLS];

void gui_cursor_reset(void) {
    cursor_px = 0ULL;
    cursor_py = 0ULL;
    cursor_on = 0U;
    cursor_saved = 0U;
}

void gui_cursor_restore_under(void) {
    uint32_t i;
    uint64_t row;
    uint64_t col;
    const struct gui_palette *pal;
    if (cursor_saved == 0U) {
        return;
    }
    pal = gui_palette();
    i = 0U;
    spinlock_acquire(&gpu_lock);
    for (row = 0ULL; row < GUI_CURSOR_H; row++) {
        for (col = 0ULL; col < GUI_CURSOR_W; col++) {
            uint64_t x = cursor_px + col;
            uint64_t y = cursor_py + row;
            uint32_t color = cursor_under[i];
            (void)surface_back_write(x, y, color);
            framebuffer_put_pixel(x, y, color);
            i++;
        }
    }
    spinlock_release(&gpu_lock);
    cursor_saved = 0U;
    (void)pal;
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
    pal = gui_palette();
    accent = pal ? pal->accent : GUI_COLOR_ACCENT;
    i = 0U;
    for (row = 0ULL; row < GUI_CURSOR_H; row++) {
        for (col = 0ULL; col < GUI_CURSOR_W; col++) {
            uint64_t x = cursor_px + col;
            uint64_t y = cursor_py + row;
            uint32_t color = framebuffer_get_pixel(x, y);
            if (color == 0U && surface_back_read(x, y, &color) != 0) {
                color = pal ? pal->client : GUI_COLOR_CLIENT;
            }
            cursor_under[i] = color;
            i++;
        }
    }
    cursor_saved = 1U;
    spinlock_acquire(&gpu_lock);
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
    (void)surface_damage(x, y, GUI_CURSOR_W, GUI_CURSOR_H);
    gui_set_status(GUI_STATUS_OK);
    return 0;
}

int gui_cursor_move(uint64_t x, uint64_t y) {
    uint64_t ox = cursor_px;
    uint64_t oy = cursor_py;
    if (gui_cursor_set(x, y) != 0) {
        return -1;
    }
    (void)surface_damage(ox, oy, GUI_CURSOR_W, GUI_CURSOR_H);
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
