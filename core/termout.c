#include "termout.h"
#include "textmetric.h"
#include "../drivers/console/console.h"

void term_compute_viewport_metrics(term_rect_t vp, int32_t raw_col, int32_t raw_row, term_viewport_metrics_t *out) {
    int32_t avail_w;
    int32_t avail_h;
    int32_t vcols;
    int32_t vrows;
    if (!out) {
        return;
    }
    avail_w = vp.w > 8 ? vp.w - 8 : 0;
    avail_h = vp.h > 8 ? vp.h - 8 : 0;
    vcols = avail_w / 8;
    vrows = avail_h / 14;
    if (vcols > TERMOUT_MAX_COLS) {
        vcols = TERMOUT_MAX_COLS;
    }
    if (vrows > TERMOUT_MAX_ROWS) {
        vrows = TERMOUT_MAX_ROWS;
    }
    out->visible_cols = vcols > 0 ? vcols : 0;
    out->visible_rows = vrows > 0 ? vrows : 0;
    if (out->visible_cols > 0) {
        out->col = raw_col < 0 ? 0 : (raw_col >= out->visible_cols ? out->visible_cols - 1 : raw_col);
    } else {
        out->col = 0;
    }
    if (out->visible_rows > 0) {
        out->row = raw_row < 0 ? 0 : (raw_row >= out->visible_rows ? out->visible_rows - 1 : raw_row);
    } else {
        out->row = 0;
    }
}

void termout_write_cell_aligned(int32_t col, int32_t row, uint8_t ch, uint32_t fg, uint32_t bg, term_rect_t vp,
                                term_rect_t clip) {
    term_viewport_metrics_t m;
    term_compute_viewport_metrics(vp, col, row, &m);
    if (col < 0 || row < 0 || col >= m.visible_cols || row >= m.visible_rows) {
        return;
    }
    console_draw_cell_rect(col, row, ch, fg, bg, vp, clip);
}

static struct termout_cell termout_buf[TERMOUT_CELLS];
static uint8_t termout_dirty[TERMOUT_ROWS];
static char termout_scroll[TERMOUT_SCROLLBACK][TERMOUT_COLS];
static uint32_t termout_scroll_count = 0;
static struct termout_state termout_st;
static void (*termout_row_hook)(uint32_t row);

void termout_set_row_hook(void (*fn)(uint32_t row)) {
    termout_row_hook = fn;
}

static void termout_mark_dirty(uint32_t row) {
    if (row < TERMOUT_ROWS && !termout_dirty[row]) {
        termout_dirty[row] = 1U;
        termout_st.dirty_rows = (uint32_t)(termout_st.dirty_rows + 1U);
        if (termout_row_hook != 0) {
            termout_row_hook(row);
        }
    }
}

static void termout_mark(uint32_t row, uint32_t col, uint32_t ch, uint32_t attr) {
    uint32_t idx;
    if (row >= TERMOUT_ROWS || col >= TERMOUT_COLS) {
        return;
    }
    if (termout_st.rows != 0U && row >= termout_st.rows) {
        return;
    }
    if (termout_st.cols != 0U && col >= termout_st.cols) {
        return;
    }
    idx = row * TERMOUT_COLS + col;
    if (idx >= TERMOUT_CELLS) {
        return;
    }
    termout_buf[idx].ch = ch;
    termout_buf[idx].attr = attr;
    termout_mark_dirty(row);
}

static void termout_capture_line(uint32_t row) {
    uint32_t c;
    uint32_t slot;
    if (termout_scroll_count < TERMOUT_SCROLLBACK) {
        slot = termout_scroll_count;
        termout_scroll_count = (uint32_t)(termout_scroll_count + 1U);
    } else {
        uint32_t i;
        for (i = 0; i + 1U < TERMOUT_SCROLLBACK; i++) {
            uint32_t j;
            for (j = 0; j < TERMOUT_COLS; j++) {
                termout_scroll[i][j] = termout_scroll[i + 1U][j];
            }
        }
        slot = TERMOUT_SCROLLBACK - 1U;
    }
    for (c = 0; c < TERMOUT_COLS; c++) {
        termout_scroll[slot][c] = (char)(termout_buf[row * TERMOUT_COLS + c].ch & 0xFFU);
    }
    termout_st.scrollback_lines = termout_scroll_count;
}

static uint32_t termout_left(void) {
    return (TERMOUT_PAD_X < TERMOUT_COLS) ? TERMOUT_PAD_X : 0U;
}

static uint32_t termout_right(void) {
    uint32_t left = termout_left();
    if (TERMOUT_COLS > left + TERMOUT_PAD_X) {
        return (uint32_t)(TERMOUT_COLS - TERMOUT_PAD_X);
    }
    return TERMOUT_COLS;
}

static uint32_t termout_top(void) {
    return (TERMOUT_PAD_Y < TERMOUT_ROWS) ? TERMOUT_PAD_Y : 0U;
}

static void termout_scroll_up(void) {
    uint32_t r;
    uint32_t c;
    uint32_t top = termout_top();
    uint32_t left = termout_left();
    uint32_t right = termout_right();
    uint32_t bottom = TERMOUT_ROWS;
    if (TERMOUT_PAD_Y < TERMOUT_ROWS) {
        bottom = (uint32_t)(TERMOUT_ROWS - TERMOUT_PAD_Y);
    }
    if (bottom <= top + 1U || right <= left) {
        return;
    }
    termout_capture_line(top);
    for (r = top; r + 1U < bottom; r++) {
        for (c = left; c < right; c++) {
            termout_buf[r * TERMOUT_COLS + c] = termout_buf[(r + 1U) * TERMOUT_COLS + c];
        }
        termout_mark_dirty(r);
    }
    for (c = left; c < right; c++) {
        termout_mark(bottom - 1U, c, ' ', (termout_st.bg << 16) | (termout_st.fg & 0xFFFFU));
    }
    if (termout_st.scrolls < 0xFFFFFFFFU) {
        termout_st.scrolls = (uint32_t)(termout_st.scrolls + 1U);
    }
}

static void termout_home(void) {
    termout_st.cursor_row = termout_top();
    termout_st.cursor_col = termout_left();
}

static void termout_newline(void) {
    uint32_t bottom = TERMOUT_ROWS;
    if (TERMOUT_PAD_Y < TERMOUT_ROWS) {
        bottom = (uint32_t)(TERMOUT_ROWS - TERMOUT_PAD_Y);
    }
    termout_st.cursor_col = termout_left();
    if (termout_st.cursor_row + 1U < bottom) {
        termout_st.cursor_row = (uint32_t)(termout_st.cursor_row + 1U);
        return;
    }
    if (termout_st.flags & TERMOUT_FLAG_SCROLL) {
        termout_scroll_up();
        termout_st.cursor_row = bottom > 0U ? bottom - 1U : termout_top();
    }
}

void termout_init(void) {
    uint32_t i;
    for (i = 0; i < TERMOUT_CELLS; i++) {
        termout_buf[i].ch = ' ';
        termout_buf[i].attr = 0x00070000U;
    }
    for (i = 0; i < TERMOUT_ROWS; i++) {
        termout_dirty[i] = 0;
    }
    termout_scroll_count = 0;
    termout_st.rows = TERMOUT_ROWS;
    termout_st.cols = TERMOUT_COLS;
    termout_st.flags = TERMOUT_FLAG_WRAP | TERMOUT_FLAG_SCROLL | TERMOUT_FLAG_ANSI;
    termout_st.fg = 7U;
    termout_st.bg = 0U;
    termout_st.wraps = 0;
    termout_st.scrolls = 0;
    termout_st.dirty_rows = 0;
    termout_st.scrollback_lines = 0;
    termout_st.ansi = 1U;
    termout_st.status = TERMOUT_STATUS_OK;
    termout_home();
}

void termout_refresh(void) {
    termout_st.ansi = (termout_st.flags & TERMOUT_FLAG_ANSI) ? 1U : 0U;
    termout_st.status = TERMOUT_STATUS_OK;
}

uint32_t termout_rows(void) {
    return termout_st.rows;
}

uint32_t termout_cols(void) {
    return termout_st.cols;
}

uint32_t termout_cursor_row(void) {
    return termout_st.cursor_row;
}

uint32_t termout_cursor_col(void) {
    return termout_st.cursor_col;
}

uint32_t termout_flags(void) {
    return termout_st.flags;
}

uint32_t termout_wraps(void) {
    return termout_st.wraps;
}

uint32_t termout_scrolls(void) {
    return termout_st.scrolls;
}

uint32_t termout_dirty_rows(void) {
    return termout_st.dirty_rows;
}

uint32_t termout_scrollback_lines(void) {
    return termout_st.scrollback_lines;
}

uint32_t termout_status(void) {
    return termout_st.status;
}

int termout_set_flags(uint32_t flags) {
    termout_st.flags = flags & (TERMOUT_FLAG_WRAP | TERMOUT_FLAG_SCROLL | TERMOUT_FLAG_ANSI);
    termout_st.ansi = (termout_st.flags & TERMOUT_FLAG_ANSI) ? 1U : 0U;
    termout_st.status = TERMOUT_STATUS_OK;
    return 0;
}

int termout_set_color(uint32_t fg, uint32_t bg) {
    if (fg > 15U || bg > 15U) {
        termout_st.status = TERMOUT_STATUS_RANGE;
        return -1;
    }
    termout_st.fg = fg;
    termout_st.bg = bg;
    termout_st.status = TERMOUT_STATUS_OK;
    return 0;
}

int termout_in_bounds(uint32_t row, uint32_t col) {
    uint32_t idx;
    if (row >= TERMOUT_ROWS || col >= TERMOUT_COLS) {
        return 0;
    }
    idx = row * TERMOUT_COLS + col;
    return (idx < TERMOUT_CELLS) ? 1 : 0;
}

int termout_set_cursor(uint32_t row, uint32_t col) {
    if (!termout_in_bounds(row, col)) {
        termout_st.status = TERMOUT_STATUS_RANGE;
        return -1;
    }
    termout_st.cursor_row = row;
    termout_st.cursor_col = col;
    termout_st.status = TERMOUT_STATUS_OK;
    return 0;
}

int termout_clear(void) {
    uint32_t i;
    for (i = 0; i < TERMOUT_CELLS; i++) {
        termout_buf[i].ch = ' ';
        termout_buf[i].attr = (termout_st.bg << 16) | (termout_st.fg & 0xFFFFU);
    }
    for (i = 0; i < TERMOUT_ROWS; i++) {
        termout_dirty[i] = 1U;
    }
    termout_home();
    termout_st.wraps = 0;
    termout_st.scrolls = 0;
    termout_st.dirty_rows = TERMOUT_ROWS;
    termout_st.status = TERMOUT_STATUS_OK;
    return 0;
}

int termout_put(uint32_t ch) {
    uint32_t attr;
    if (ch == '\n') {
        termout_newline();
        termout_st.status = TERMOUT_STATUS_OK;
        return 0;
    }
    if (ch == '\r') {
        termout_st.cursor_col = termout_left();
        termout_st.status = TERMOUT_STATUS_OK;
        return 0;
    }
    if (ch == '\b') {
        if (termout_st.cursor_col > termout_left()) {
            termout_st.cursor_col = (uint32_t)(termout_st.cursor_col - 1U);
            termout_mark(termout_st.cursor_row, termout_st.cursor_col, ' ',
                         (termout_st.bg << 16) | (termout_st.fg & 0xFFFFU));
        }
        termout_st.status = TERMOUT_STATUS_OK;
        return 0;
    }
    if (ch == '\t') {
        uint32_t next = ((termout_st.cursor_col / TERMOUT_TAB) + 1U) * TERMOUT_TAB;
        uint32_t right = termout_right();
        if (next >= right) {
            if (termout_st.flags & TERMOUT_FLAG_WRAP) {
                if (termout_st.wraps < 0xFFFFFFFFU) {
                    termout_st.wraps = (uint32_t)(termout_st.wraps + 1U);
                }
                termout_newline();
            } else if (right > termout_left()) {
                termout_st.cursor_col = right - 1U;
            }
        } else {
            while (termout_st.cursor_col < next) {
                termout_mark(termout_st.cursor_row, termout_st.cursor_col, ' ',
                             (termout_st.bg << 16) | (termout_st.fg & 0xFFFFU));
                termout_st.cursor_col = (uint32_t)(termout_st.cursor_col + 1U);
            }
        }
        termout_st.status = TERMOUT_STATUS_OK;
        return 0;
    }
    attr = (termout_st.bg << 16) | ((termout_st.fg & 0xFFFFU) | (termout_st.ansi ? 0x100U : 0U));
    termout_mark(termout_st.cursor_row, termout_st.cursor_col, ch, attr);
    if (termout_st.cursor_col + 1U < termout_right()) {
        termout_st.cursor_col = (uint32_t)(termout_st.cursor_col + 1U);
    } else if (termout_st.flags & TERMOUT_FLAG_WRAP) {
        if (termout_st.wraps < 0xFFFFFFFFU) {
            termout_st.wraps = (uint32_t)(termout_st.wraps + 1U);
        }
        termout_newline();
    }
    termout_st.status = TERMOUT_STATUS_OK;
    return 0;
}

int termout_puts(const char *text) {
    if (!text) {
        return -1;
    }
    while (*text) {
        if (termout_put((uint32_t)(uint8_t)*text) != 0) {
            return -1;
        }
        text++;
    }
    return 0;
}

int termout_row_dirty(uint32_t row) {
    if (row >= TERMOUT_ROWS) {
        return 0;
    }
    return termout_dirty[row] ? 1 : 0;
}

int termout_copy_row(uint32_t row, char *out, uint32_t max) {
    uint32_t c;
    uint32_t n;
    if (!out || max == 0U || row >= TERMOUT_ROWS) {
        return -1;
    }
    n = max > 1U ? max - 1U : 0U;
    if (n > TERMOUT_COLS) {
        n = TERMOUT_COLS;
    }
    for (c = 0U; c < n; c++) {
        uint32_t ch = termout_buf[row * TERMOUT_COLS + c].ch;
        out[c] = ch == 0U ? ' ' : (char)(ch & 0xFFU);
    }
    out[n > 0U ? n : 0U] = '\0';
    return 0;
}

uint64_t termout_pixel_offset(uint64_t x, uint64_t y) {
    return textmetric_pixel_offset(x, y);
}

const struct termout_cell *termout_cell(uint32_t row, uint32_t col) {
    if (row >= TERMOUT_ROWS || col >= TERMOUT_COLS) {
        return 0;
    }
    return &termout_buf[row * TERMOUT_COLS + col];
}

const struct termout_state *termout_get(void) {
    return &termout_st;
}

int termout_self_test(void) {
    uint32_t i;
    termout_init();
    if (termout_set_flags(TERMOUT_FLAG_WRAP | TERMOUT_FLAG_SCROLL | TERMOUT_FLAG_ANSI) != 0) {
        return -1;
    }
    if (termout_clear() != 0) {
        return -1;
    }
    {
        uint32_t width = (uint32_t)(termout_right() - termout_left());
        for (i = 0; i < width; i++) {
            if (termout_put('T') != 0) {
                return -1;
            }
        }
    }
    if (termout_wraps() != 1U || termout_dirty_rows() == 0U) {
        return -1;
    }
    if (!termout_cell(termout_top(), termout_left()) ||
        termout_cell(termout_top(), termout_left())->ch != 'T') {
        return -1;
    }
    if (termout_pixel_offset(2ULL, 1ULL) != textmetric_pixel_offset(2ULL, 1ULL)) {
        return -1;
    }
    if (termout_set_cursor(TERMOUT_ROWS, 0U) == 0) {
        return -1;
    }
    if (!termout_in_bounds(termout_top(), termout_left()) ||
        termout_in_bounds(TERMOUT_ROWS, 0U)) {
        return -1;
    }
    return 0;
}
