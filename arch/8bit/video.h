#ifndef ARCH_8BIT_VIDEO_H
#define ARCH_8BIT_VIDEO_H

#include <stdint.h>
#include "width.h"

#define VID8_ROWS 8U
#define VID8_COLS 16U
#define VID8_CELLS (VID8_ROWS * VID8_COLS)
#define VID8_PALETTE_CAP 16U
#define VID8_CELL_BYTES 2U
#define TYPE8_GAP_DEFAULT 2U
#define TYPE8_WORD_DEFAULT 8U
#define TYPE8_LINE_DEFAULT 12U
#define TYPE8_ORIGIN_X_DEFAULT 3U
#define TYPE8_ORIGIN_Y_DEFAULT 3U

#define VID8_STATUS_OK 0U
#define VID8_STATUS_DENIED 1U
#define VID8_STATUS_RANGE 2U
#define VID8_STATUS_FULL 3U

struct vid8_cell {
    uint8_t ch;
    uint8_t attr;
};

struct type8_metrics {
    uint8_t glyph_w;
    uint8_t glyph_h;
    uint8_t char_gap8;
    uint8_t word_gap8;
    uint8_t line_step8;
    uint8_t origin_x8;
    uint8_t origin_y8;
    uint8_t char_step8;
    uint8_t stride8;
};

void vid8_init(void);
uint8_t vid8_rows(void);
uint8_t vid8_cols(void);
uint8_t vid8_cursor_row(void);
uint8_t vid8_cursor_col(void);
uint8_t vid8_palette_index(void);
uint8_t vid8_status(void);
int vid8_set_cursor(uint8_t row, uint8_t col);
int vid8_set_palette(uint8_t index);
int vid8_put_glyph(uint8_t ch, uint8_t attr);
int vid8_clear(uint8_t attr);
const struct vid8_cell *vid8_cell(uint8_t row, uint8_t col);
uint8_t vid8_cell_index(uint8_t row, uint8_t col);
uint8_t vid8_cell_offset(uint8_t row, uint8_t col);
uint8_t glyph8_width(void);
uint8_t glyph8_height(void);
int glyph8_set_size(uint8_t width, uint8_t height);
uint8_t type8_char_gap(void);
uint8_t type8_word_gap(void);
uint8_t type8_line_step(void);
uint8_t type8_origin_x(void);
uint8_t type8_origin_y(void);
uint8_t type8_char_step(void);
uint8_t type8_stride(void);
int type8_set_spacing(uint8_t char_gap, uint8_t word_gap, uint8_t line_step);
int type8_set_origin(uint8_t origin_x, uint8_t origin_y);
const struct type8_metrics *type8_get(void);
int vid8_self_test(void);

#endif
