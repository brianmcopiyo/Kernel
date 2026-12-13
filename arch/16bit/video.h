#ifndef ARCH_16BIT_VIDEO_H
#define ARCH_16BIT_VIDEO_H

#include <stdint.h>
#include "width.h"

#define VID16_ADDR_LIMIT 0xFFFFFU
#define VID16_PAGE_CAP 4U
#define VID16_MODE_TEXT40 0U
#define VID16_MODE_TEXT80 1U
#define VID16_MODE_CGA 2U
#define TYPE16_GAP_DEFAULT 2U
#define TYPE16_WORD_DEFAULT 14U
#define TYPE16_LINE_DEFAULT 12U
#define TYPE16_MARGIN_X_DEFAULT 3U
#define TYPE16_MARGIN_Y_DEFAULT 3U

#define VID16_STATUS_OK 0U
#define VID16_STATUS_DENIED 1U
#define VID16_STATUS_RANGE 2U
#define VID16_STATUS_BADMODE 3U

struct vid16_desc {
    uint16_t segment;
    uint16_t offset;
    uint16_t rows;
    uint16_t cols;
    uint16_t mode;
    uint16_t attribute;
    uint16_t page;
    uint16_t cursor_row;
    uint16_t cursor_col;
};

struct type16_metrics {
    uint16_t glyph_w;
    uint16_t glyph_h;
    uint16_t char_adv16;
    uint16_t char_gap16;
    uint16_t word_adv16;
    uint16_t line_adv16;
    uint16_t margin_x16;
    uint16_t margin_y16;
};

void vid16_init(void);
uint16_t vid16_rows(void);
uint16_t vid16_cols(void);
uint16_t vid16_mode(void);
uint16_t vid16_page(void);
uint16_t vid16_cursor_row(void);
uint16_t vid16_cursor_col(void);
uint16_t vid16_attribute(void);
uint16_t vid16_status(void);
int vid16_range_ok(uint16_t segment, uint16_t offset, uint16_t bytes);
int vid16_set_mode(uint16_t mode);
int vid16_set_page(uint16_t page);
int vid16_set_cursor(uint16_t row, uint16_t col);
int vid16_set_attribute(uint16_t attr);
int vid16_write_char(uint16_t ch);
const struct vid16_desc *vid16_get(void);
int mode16_set(uint16_t mode);
uint16_t mode16_get(void);
uint16_t type16_glyph_w(void);
uint16_t type16_glyph_h(void);
uint16_t type16_char_adv(void);
uint16_t type16_char_gap(void);
uint16_t type16_word_adv(void);
uint16_t type16_line_adv(void);
uint16_t type16_margin_x(void);
uint16_t type16_margin_y(void);
int type16_set_glyph(uint16_t width, uint16_t height);
int type16_set_spacing(uint16_t char_gap, uint16_t word_adv, uint16_t line_adv);
int type16_set_margin(uint16_t margin_x, uint16_t margin_y);
int type16_advance_cursor(uint16_t ch);
const struct type16_metrics *type16_get(void);
int vid16_self_test(void);

#endif
