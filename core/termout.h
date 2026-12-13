#ifndef CORE_TERMOUT_H
#define CORE_TERMOUT_H

#include <stdint.h>

enum {
    TERMOUT_MAX_ROWS = 48,
    TERMOUT_MAX_COLS = 80
};

#define TERMOUT_ROWS 48U
#define TERMOUT_COLS 80U
#define TERMOUT_CELLS (TERMOUT_ROWS * TERMOUT_COLS)

typedef struct {
    int32_t x;
    int32_t y;
    int32_t w;
    int32_t h;
} term_rect_t;

typedef struct {
    int32_t col;
    int32_t row;
    int32_t visible_cols;
    int32_t visible_rows;
} term_viewport_metrics_t;

void term_compute_viewport_metrics(term_rect_t vp, int32_t raw_col, int32_t raw_row, term_viewport_metrics_t *out);
void termout_write_cell_aligned(int32_t col, int32_t row, uint8_t ch, uint32_t fg, uint32_t bg, term_rect_t vp,
                                term_rect_t clip);
#define TERMOUT_SCROLLBACK 64U
#define TERMOUT_TAB 8U
#define TERMOUT_PAD_X 1U
#define TERMOUT_PAD_Y 1U

#define TERMOUT_FLAG_WRAP 1U
#define TERMOUT_FLAG_SCROLL 2U
#define TERMOUT_FLAG_ANSI 4U

#define TERMOUT_STATUS_OK 0U
#define TERMOUT_STATUS_RANGE 1U

struct termout_cell {
    uint32_t ch;
    uint32_t attr;
};

struct termout_state {
    uint32_t rows;
    uint32_t cols;
    uint32_t cursor_row;
    uint32_t cursor_col;
    uint32_t flags;
    uint32_t fg;
    uint32_t bg;
    uint32_t wraps;
    uint32_t scrolls;
    uint32_t dirty_rows;
    uint32_t scrollback_lines;
    uint32_t ansi;
    uint32_t status;
};

void termout_init(void);
void termout_set_row_hook(void (*fn)(uint32_t row));
void termout_refresh(void);
uint32_t termout_rows(void);
uint32_t termout_cols(void);
uint32_t termout_cursor_row(void);
uint32_t termout_cursor_col(void);
uint32_t termout_flags(void);
uint32_t termout_wraps(void);
uint32_t termout_scrolls(void);
uint32_t termout_dirty_rows(void);
uint32_t termout_scrollback_lines(void);
uint32_t termout_status(void);
int termout_set_flags(uint32_t flags);
int termout_set_color(uint32_t fg, uint32_t bg);
int termout_in_bounds(uint32_t row, uint32_t col);
int termout_set_cursor(uint32_t row, uint32_t col);
int termout_clear(void);
int termout_put(uint32_t ch);
int termout_puts(const char *text);
int termout_row_dirty(uint32_t row);
int termout_copy_row(uint32_t row, char *out, uint32_t max);
uint64_t termout_pixel_offset(uint64_t x, uint64_t y);
const struct termout_cell *termout_cell(uint32_t row, uint32_t col);
const struct termout_state *termout_get(void);
int termout_self_test(void);

#endif
