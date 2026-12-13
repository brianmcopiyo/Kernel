#include "internal.h"

struct term32_cell term32_buf[TERM32_CELLS];
uint8_t term32_dirty[TERM32_ROWS];
struct term32_log_entry term32_log_ring[TERM32_LOG_CAP];
struct term32_state term32_st;

int term32_priv_ok(void) {
    if (priv32_is_user()) {
        term32_st.status = TERM32_STATUS_DENIED;
        return 0;
    }
    return 1;
}

void term32_mark_dirty(uint32_t row) {
    if (row < TERM32_ROWS && !term32_dirty[row]) {
        term32_dirty[row] = 1U;
        term32_st.dirty_rows = (uint32_t)(term32_st.dirty_rows + 1U);
    }
}

void term32_mark(uint32_t row, uint32_t col, uint32_t ch, uint32_t attr) {
    uint32_t idx;
    if (row >= TERM32_ROWS || col >= TERM32_COLS) {
        return;
    }
    if (!variant_mul32_ok(row, TERM32_COLS, &idx)) {
        return;
    }
    if (!variant_span32_ok(idx, col + 1U)) {
        return;
    }
    idx = idx + col;
    if (idx >= TERM32_CELLS) {
        return;
    }
    term32_buf[idx].ch = ch;
    term32_buf[idx].attr = attr;
    term32_mark_dirty(row);
}

void term32_scroll_up(void) {
    uint32_t r;
    uint32_t c;
    for (r = 0; r + 1U < TERM32_ROWS; r++) {
        for (c = 0; c < TERM32_COLS; c++) {
            term32_buf[r * TERM32_COLS + c] = term32_buf[(r + 1U) * TERM32_COLS + c];
        }
        term32_dirty[r] = 1U;
    }
    for (c = 0; c < TERM32_COLS; c++) {
        term32_mark(TERM32_ROWS - 1U, c, ' ', (term32_st.bg << 16) | (term32_st.fg & 0xFFFFU));
    }
    term32_st.dirty_rows = TERM32_ROWS;
    if (term32_st.scrolls < 0xFFFFFFFFU) {
        term32_st.scrolls = (uint32_t)(term32_st.scrolls + 1U);
    }
}

uint32_t term32_left(void) {
    return (TERM32_PAD_X < TERM32_COLS) ? TERM32_PAD_X : 0U;
}

uint32_t term32_right(void) {
    uint32_t left = term32_left();
    if (TERM32_COLS > left + TERM32_PAD_X) {
        return (uint32_t)(TERM32_COLS - TERM32_PAD_X);
    }
    return TERM32_COLS;
}

uint32_t term32_top(void) {
    return (TERM32_PAD_Y < TERM32_ROWS) ? TERM32_PAD_Y : 0U;
}

void term32_home(void) {
    term32_st.cursor_row = term32_top();
    term32_st.cursor_col = term32_left();
}

void term32_newline(void) {
    term32_st.cursor_col = term32_left();
    if (term32_st.cursor_row + 1U < TERM32_ROWS) {
        term32_st.cursor_row = (uint32_t)(term32_st.cursor_row + 1U);
        return;
    }
    if (term32_st.flags & TERM32_FLAG_SCROLL) {
        term32_scroll_up();
        term32_st.cursor_row = TERM32_ROWS - 1U;
    }
}

void term32_init(void) {
    uint32_t i;
    for (i = 0; i < TERM32_CELLS; i++) {
        term32_buf[i].ch = ' ';
        term32_buf[i].attr = 0x00070000U;
    }
    for (i = 0; i < TERM32_ROWS; i++) {
        term32_dirty[i] = 0;
    }
    for (i = 0; i < TERM32_LOG_CAP; i++) {
        term32_log_ring[i].used = 0;
        term32_log_ring[i].level = 0;
        term32_log_ring[i].code = 0;
        term32_log_ring[i].stamp = 0;
    }
    term32_st.rows = TERM32_ROWS;
    term32_st.cols = TERM32_COLS;
    term32_st.flags = TERM32_FLAG_WRAP | TERM32_FLAG_ANSI;
    term32_st.level = TERM32_LEVEL_INFO;
    term32_st.fg = 7U;
    term32_st.bg = 0U;
    term32_st.wraps = 0;
    term32_st.scrolls = 0;
    term32_st.dirty_rows = 0;
    term32_st.log_count = 0;
    term32_st.log_seq = 0;
    term32_st.filter = TERM32_LEVEL_INFO;
    term32_st.theme = TERM32_THEME_DEFAULT;
    term32_st.status = TERM32_STATUS_OK;
    term32_home();
}

uint32_t term32_rows(void) {
    return term32_st.rows;
}

uint32_t term32_cols(void) {
    return term32_st.cols;
}

uint32_t term32_cursor_row(void) {
    return term32_st.cursor_row;
}

uint32_t term32_cursor_col(void) {
    return term32_st.cursor_col;
}

uint32_t term32_flags(void) {
    return term32_st.flags;
}

uint32_t term32_level(void) {
    return term32_st.level;
}

uint32_t term32_fg(void) {
    return term32_st.fg;
}

uint32_t term32_bg(void) {
    return term32_st.bg;
}

uint32_t term32_wraps(void) {
    return term32_st.wraps;
}

uint32_t term32_scrolls(void) {
    return term32_st.scrolls;
}

uint32_t term32_dirty_rows(void) {
    return term32_st.dirty_rows;
}

uint32_t term32_log_count(void) {
    return term32_st.log_count;
}

uint32_t term32_status(void) {
    return term32_st.status;
}

int term32_set_flags(uint32_t flags) {
    if (!term32_priv_ok()) {
        return -1;
    }
    term32_st.flags = flags & (TERM32_FLAG_WRAP | TERM32_FLAG_SCROLL | TERM32_FLAG_ANSI);
    term32_st.status = TERM32_STATUS_OK;
    return 0;
}

int term32_set_level(uint32_t level) {
    if (!term32_priv_ok()) {
        return -1;
    }
    if (level > TERM32_LEVEL_FATAL) {
        term32_st.status = TERM32_STATUS_RANGE;
        return -1;
    }
    term32_st.level = level;
    term32_st.status = TERM32_STATUS_OK;
    return 0;
}

int term32_set_color(uint32_t fg, uint32_t bg) {
    if (!term32_priv_ok()) {
        return -1;
    }
    if (fg > 15U || bg > 15U) {
        term32_st.status = TERM32_STATUS_RANGE;
        return -1;
    }
    term32_st.fg = fg;
    term32_st.bg = bg;
    term32_st.status = TERM32_STATUS_OK;
    return 0;
}

int term32_set_cursor(uint32_t row, uint32_t col) {
    if (!term32_priv_ok()) {
        return -1;
    }
    if (row >= TERM32_ROWS || col >= TERM32_COLS) {
        term32_st.status = TERM32_STATUS_RANGE;
        return -1;
    }
    term32_st.cursor_row = row;
    term32_st.cursor_col = col;
    (void)gpu32_set_cursor(row, col);
    term32_st.status = TERM32_STATUS_OK;
    return 0;
}

int term32_clear(void) {
    uint32_t i;
    if (!term32_priv_ok()) {
        return -1;
    }
    for (i = 0; i < TERM32_CELLS; i++) {
        term32_buf[i].ch = ' ';
        term32_buf[i].attr = (term32_st.bg << 16) | (term32_st.fg & 0xFFFFU);
    }
    for (i = 0; i < TERM32_ROWS; i++) {
        term32_dirty[i] = 1U;
    }
    for (i = 0; i < TERM32_LOG_CAP; i++) {
        term32_log_ring[i].used = 0;
        term32_log_ring[i].level = 0;
        term32_log_ring[i].code = 0;
        term32_log_ring[i].stamp = 0;
    }
    term32_home();
    term32_st.wraps = 0;
    term32_st.scrolls = 0;
    term32_st.dirty_rows = TERM32_ROWS;
    term32_st.log_count = 0;
    term32_st.log_seq = 0;
    term32_st.status = TERM32_STATUS_OK;
    return 0;
}

