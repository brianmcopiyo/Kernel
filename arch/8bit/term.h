#ifndef ARCH_8BIT_TERM_H
#define ARCH_8BIT_TERM_H

#include <stdint.h>
#include "width.h"

#define TERM8_ROWS 8U
#define TERM8_COLS 16U
#define TERM8_CELLS (TERM8_ROWS * TERM8_COLS)
#define TERM8_TAB 4U
#define TERM8_PAD_X 1U
#define TERM8_PAD_Y 1U

#define TERM8_LEVEL_INFO 0U
#define TERM8_LEVEL_WARN 1U
#define TERM8_LEVEL_ERROR 2U
#define TERM8_HINT_CAP 16U
#define TERM8_HIST_CAP 4U

#define TERM8_FLAG_WRAP 1U
#define TERM8_FLAG_SCROLL 2U

#define TERM8_STATUS_OK 0U
#define TERM8_STATUS_DENIED 1U
#define TERM8_STATUS_RANGE 2U

struct term8_cell {
    uint8_t ch;
    uint8_t attr;
};

void term8_init(void);
uint8_t term8_rows(void);
uint8_t term8_cols(void);
uint8_t term8_cursor_row(void);
uint8_t term8_cursor_col(void);
uint8_t term8_flags(void);
uint8_t term8_level(void);
uint8_t term8_wraps(void);
uint8_t term8_scrolls(void);
uint8_t term8_status(void);
int term8_set_flags(uint8_t flags);
int term8_set_level(uint8_t level);
int term8_cursor_ok(uint8_t row, uint8_t col);
int term8_set_cursor(uint8_t row, uint8_t col);
int term8_clear(void);
int term8_put(uint8_t ch);
int term8_log(uint8_t level, uint8_t code);
uint8_t term8_tag(uint8_t level);
int term8_set_filter(uint8_t min_level);
uint8_t term8_filter(void);
int term8_hint(uint8_t prefix, uint8_t *hits);
int term8_hist_push(uint8_t code);
uint8_t term8_hist_count(void);
uint8_t term8_hist_last(void);
const struct term8_cell *term8_cell(uint8_t row, uint8_t col);
int term8_self_test(void);

#endif
