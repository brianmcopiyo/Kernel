#ifndef ARCH_32BIT_TERM_H
#define ARCH_32BIT_TERM_H

#include <stdint.h>
#include "width.h"

#define TERM32_ROWS 25U
#define TERM32_COLS 80U
#define TERM32_CELLS (TERM32_ROWS * TERM32_COLS)
#define TERM32_TAB 8U
#define TERM32_LOG_CAP 16U
#define TERM32_PAD_X 1U
#define TERM32_PAD_Y 1U

#define TERM32_LEVEL_INFO 0U
#define TERM32_LEVEL_DEBUG 1U
#define TERM32_LEVEL_WARN 2U
#define TERM32_LEVEL_ERROR 3U
#define TERM32_LEVEL_TRACE 4U
#define TERM32_LEVEL_SUCCESS 5U
#define TERM32_LEVEL_FATAL 6U
#define TERM32_TABLE_WIDTH 16U
#define TERM32_THEME_DEFAULT 0U
#define TERM32_THEME_AMBER 1U
#define TERM32_THEME_GREEN 2U

#define TERM32_FLAG_WRAP 1U
#define TERM32_FLAG_SCROLL 2U
#define TERM32_FLAG_ANSI 4U

#define TERM32_STATUS_OK 0U
#define TERM32_STATUS_DENIED 1U
#define TERM32_STATUS_RANGE 2U

struct term32_cell {
    uint32_t ch;
    uint32_t attr;
};

struct term32_log_entry {
    uint32_t level;
    uint32_t code;
    uint32_t stamp;
    uint8_t used;
};

struct term32_state {
    uint32_t rows;
    uint32_t cols;
    uint32_t cursor_row;
    uint32_t cursor_col;
    uint32_t flags;
    uint32_t level;
    uint32_t fg;
    uint32_t bg;
    uint32_t wraps;
    uint32_t scrolls;
    uint32_t dirty_rows;
    uint32_t log_count;
    uint32_t log_seq;
    uint32_t filter;
    uint32_t theme;
    uint32_t status;
};

void term32_init(void);
uint32_t term32_rows(void);
uint32_t term32_cols(void);
uint32_t term32_cursor_row(void);
uint32_t term32_cursor_col(void);
uint32_t term32_flags(void);
uint32_t term32_level(void);
uint32_t term32_fg(void);
uint32_t term32_bg(void);
uint32_t term32_wraps(void);
uint32_t term32_scrolls(void);
uint32_t term32_dirty_rows(void);
uint32_t term32_log_count(void);
uint32_t term32_status(void);
int term32_set_flags(uint32_t flags);
int term32_set_level(uint32_t level);
int term32_set_color(uint32_t fg, uint32_t bg);
int term32_set_cursor(uint32_t row, uint32_t col);
int term32_clear(void);
int term32_put(uint32_t ch);
int term32_log(uint32_t level, uint32_t code);
uint32_t term32_tag(uint32_t level);
int term32_set_filter(uint32_t min_level);
uint32_t term32_filter(void);
int term32_search(uint32_t code, uint32_t *hits);
int term32_set_theme(uint32_t theme);
uint32_t term32_theme(void);
uint32_t term32_table_pad(uint32_t width);
uint32_t term32_progress(uint32_t percent);
int term32_row_dirty(uint32_t row);
const struct term32_cell *term32_cell(uint32_t row, uint32_t col);
const struct term32_log_entry *term32_log_get(uint32_t index);
const struct term32_state *term32_get(void);
int term32_self_test(void);

#endif
