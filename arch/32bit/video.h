#ifndef ARCH_32BIT_VIDEO_H
#define ARCH_32BIT_VIDEO_H

#include <stdint.h>
#include "width.h"

#define FB32_MAX_WIDTH 1024U
#define FB32_MAX_HEIGHT 768U
#define FB32_FMT_RGB332 1U
#define FB32_FMT_RGB565 2U
#define FB32_FMT_XRGB8888 3U
#define FB32_GLYPH_ROWS 8U
#define FB32_GLYPH_COLS 8U
#define TYPE32_GAP_DEFAULT 2U
#define TYPE32_WORD_DEFAULT 8U
#define TYPE32_LEAD_DEFAULT 14U
#define TYPE32_MARGIN_DEFAULT 10U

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
    uint32_t glyphs;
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

struct type32_metrics {
    uint32_t glyph_w;
    uint32_t glyph_h;
    uint32_t char_gap;
    uint32_t word_gap;
    uint32_t line_leading;
    uint32_t char_adv;
    uint32_t margin_x;
    uint32_t margin_y;
    uint32_t wrap_x;
    uint32_t wrap_y;
    uint32_t fg;
    uint32_t bg;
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
uint32_t fb32_glyphs(void);
uint32_t fb32_faults(void);
uint32_t fb32_pixel_offset(uint32_t x, uint32_t y);
int fb32_set_mode(uint32_t width, uint32_t height, uint32_t format);
int fb32_set_clip(uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1);
typedef struct {
    uint32_t x;
    uint32_t y;
    uint32_t w;
    uint32_t h;
    uint32_t color;
} fb32_rect_t;

int fb32_clear(uint32_t color);
int fb32_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color);
void fb32_fill_rect_u32(uint32_t *fb32, uint32_t pitch_pixels, uint32_t fb_w, uint32_t fb_h, fb32_rect_t r);
int fb32_blit(uint32_t dx, uint32_t dy, uint32_t sx, uint32_t sy, uint32_t w, uint32_t h);
int fb32_put_pixel(uint32_t x, uint32_t y, uint32_t color);
uint32_t fb32_get_pixel(uint32_t x, uint32_t y);
int fb32_draw_glyph(uint32_t x, uint32_t y, const uint8_t *rows, uint32_t fg, uint32_t bg);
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
uint32_t type32_glyph_w(void);
uint32_t type32_glyph_h(void);
uint32_t type32_char_gap(void);
uint32_t type32_word_gap(void);
uint32_t type32_line_leading(void);
uint32_t type32_char_adv(void);
uint32_t type32_margin_x(void);
uint32_t type32_margin_y(void);
uint32_t type32_wrap_x(void);
uint32_t type32_wrap_y(void);
int type32_set_glyph(uint32_t width, uint32_t height);
int type32_set_spacing(uint32_t char_gap, uint32_t word_gap, uint32_t line_leading);
int type32_set_margins(uint32_t margin_x, uint32_t margin_y, uint32_t wrap_x, uint32_t wrap_y);
int type32_set_colors(uint32_t fg, uint32_t bg);
int type32_plot_char(uint32_t col, uint32_t row, const uint8_t *rows);
const struct type32_metrics *type32_get(void);
int fb32_self_test(void);

#endif
