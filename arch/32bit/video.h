#ifndef ARCH_32BIT_VIDEO_H
#define ARCH_32BIT_VIDEO_H

#include <stdint.h>
#include "width.h"

#define FB32_MAX_WIDTH 1024U
#define FB32_MAX_HEIGHT 768U
#define FB32_FMT_RGB332 1U
#define FB32_FMT_RGB565 2U
#define FB32_FMT_XRGB8888 3U

#define FB32_STATUS_OK 0U
#define FB32_STATUS_DENIED 1U
#define FB32_STATUS_RANGE 2U
#define FB32_STATUS_CLIP 3U
#define FB32_STATUS_BADFMT 4U

struct fb32_surface {
    uint32_t width;
    uint32_t height;
    uint32_t pitch;
    uint32_t format;
    uint32_t bpp;
    uint32_t clip_x0;
    uint32_t clip_y0;
    uint32_t clip_x1;
    uint32_t clip_y1;
    uint32_t clears;
    uint32_t fills;
    uint32_t blits;
    uint32_t faults;
};

struct gpu32_state {
    uint32_t active;
    uint32_t commands;
    uint32_t cursor_row;
    uint32_t cursor_col;
    uint32_t scroll;
    uint32_t color;
};

void fb32_init(void);
uint32_t fb32_width(void);
uint32_t fb32_height(void);
uint32_t fb32_pitch(void);
uint32_t fb32_format(void);
uint32_t fb32_bpp(void);
uint32_t fb32_status(void);
uint32_t fb32_clears(void);
uint32_t fb32_fills(void);
uint32_t fb32_blits(void);
uint32_t fb32_faults(void);
int fb32_set_mode(uint32_t width, uint32_t height, uint32_t format);
int fb32_set_clip(uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1);
int fb32_clear(uint32_t color);
int fb32_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
int fb32_blit(uint32_t dx, uint32_t dy, uint32_t sx, uint32_t sy, uint32_t w, uint32_t h);
const struct fb32_surface *fb32_get(void);
void gpu32_init(void);
uint32_t gpu32_active(void);
uint32_t gpu32_commands(void);
uint32_t gpu32_cursor_row(void);
uint32_t gpu32_cursor_col(void);
uint32_t gpu32_scroll(void);
uint32_t gpu32_color(void);
int gpu32_set_cursor(uint32_t row, uint32_t col);
int gpu32_set_color(uint32_t color);
int gpu32_note_command(void);
const struct gpu32_state *gpu32_get(void);
int fb32_self_test(void);

#endif
