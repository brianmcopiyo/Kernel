#ifndef ARCH_16BIT_TERM_H
#define ARCH_16BIT_TERM_H

#include <stdint.h>
#include "width.h"

#define TERM16_ROWS 25U
#define TERM16_COLS 80U
#define TERM16_CELLS (TERM16_ROWS * TERM16_COLS)
#define TERM16_TAB 8U
#define TERM16_SCROLL_ROWS 4U
#define TERM16_PAD_X 1U
#define TERM16_PAD_Y 1U

#define TERM16_LEVEL_INFO 0U
#define TERM16_LEVEL_DEBUG 1U
#define TERM16_LEVEL_WARN 2U
#define TERM16_LEVEL_ERROR 3U
#define TERM16_LEVEL_TRACE 4U
#define TERM16_HINT_CAP 16U
#define TERM16_HIST_CAP 8U
#define TERM16_TABLE_WIDTH 12U

#define TERM16_FLAG_WRAP 1U
#define TERM16_FLAG_SCROLL 2U

#define TERM16_STATUS_OK 0U
#define TERM16_STATUS_DENIED 1U
#define TERM16_STATUS_RANGE 2U

struct term16_cell {
    uint16_t ch;
    uint16_t attr;
};

struct term16_state {
    uint16_t segment;
    uint16_t offset;
    uint16_t rows;
    uint16_t cols;
    uint16_t cursor_row;
    uint16_t cursor_col;
    uint16_t flags;
    uint16_t level;
    uint16_t wraps;
    uint16_t scrolls;
    uint16_t status;
};

void term16_init(void);
uint16_t term16_rows(void);
uint16_t term16_cols(void);
uint16_t term16_cursor_row(void);
uint16_t term16_cursor_col(void);
uint16_t term16_flags(void);
uint16_t term16_level(void);
uint16_t term16_wraps(void);
uint16_t term16_scrolls(void);
uint16_t term16_status(void);
uint16_t term16_segment(void);
uint16_t term16_offset(void);
int term16_set_flags(uint16_t flags);
int term16_set_level(uint16_t level);
int term16_offset_ok(uint16_t row, uint16_t col);
int term16_set_cursor(uint16_t row, uint16_t col);
int term16_clear(void);
int term16_put(uint16_t ch);
int term16_log(uint16_t level, uint16_t code);
uint16_t term16_tag(uint16_t level);
int term16_set_filter(uint16_t min_level);
uint16_t term16_filter(void);
int term16_complete(uint16_t prefix, uint16_t *hits);
int term16_hist_push(uint16_t code);
uint16_t term16_hist_count(void);
uint16_t term16_hist_last(void);
uint16_t term16_table_pad(uint16_t width);
const struct term16_cell *term16_cell(uint16_t row, uint16_t col);
const struct term16_state *term16_get(void);
int term16_self_test(void);

#endif
