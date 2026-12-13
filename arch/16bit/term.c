#include "term.h"
#include "priv.h"
#include "ipc.h"
#include "video.h"
#include "interrupt.h"

static struct term16_cell term16_buf[TERM16_CELLS];
static struct term16_state term16_st;
static uint16_t term16_min_level = TERM16_LEVEL_INFO;
static uint16_t term16_hist[TERM16_HIST_CAP];
static uint16_t term16_hist_len = 0;
static const uint16_t term16_catalog[TERM16_HINT_CAP] = {
    's', 't', 'b', 'v', 'p', 'n', 'd', 'a', 'i', 'c', 'm', 'h', 'w', 'e', 'r', 'l'
};

static int term16_priv_ok(void) {
    if (priv16_is_user() && !priv16_segment_allowed(0xB800U, 0U)) {
        term16_st.status = TERM16_STATUS_DENIED;
        return 0;
    }
    return 1;
}

static void term16_mark(uint16_t row, uint16_t col, uint16_t ch, uint16_t attr) {
    uint16_t idx;
    if (row >= TERM16_ROWS || col >= TERM16_COLS) {
        return;
    }
    idx = (uint16_t)(row * TERM16_COLS + col);
    if (idx >= TERM16_CELLS) {
        return;
    }
    term16_buf[idx].ch = ch;
    term16_buf[idx].attr = attr;
}

static void term16_scroll_up(void) {
    uint16_t r;
    uint16_t c;
    for (r = 0; r + 1U < TERM16_ROWS; r++) {
        for (c = 0; c < TERM16_COLS; c++) {
            term16_buf[r * TERM16_COLS + c] = term16_buf[(r + 1U) * TERM16_COLS + c];
        }
    }
    for (c = 0; c < TERM16_COLS; c++) {
        term16_mark((uint16_t)(TERM16_ROWS - 1U), c, ' ', 0x07U);
    }
    if (term16_st.scrolls < 0xFFFFU) {
        term16_st.scrolls = (uint16_t)(term16_st.scrolls + 1U);
    }
}

static uint16_t term16_left(void) {
    return (TERM16_PAD_X < TERM16_COLS) ? TERM16_PAD_X : 0U;
}

static uint16_t term16_right(void) {
    uint16_t left = term16_left();
    if (TERM16_COLS > left + TERM16_PAD_X) {
        return (uint16_t)(TERM16_COLS - TERM16_PAD_X);
    }
    return TERM16_COLS;
}

static uint16_t term16_top(void) {
    return (TERM16_PAD_Y < TERM16_ROWS) ? TERM16_PAD_Y : 0U;
}

static void term16_home(void) {
    term16_st.cursor_row = term16_top();
    term16_st.cursor_col = term16_left();
    term16_st.offset = (uint16_t)((term16_st.cursor_row * TERM16_COLS + term16_st.cursor_col) * 2U);
}

static void term16_newline(void) {
    term16_st.cursor_col = term16_left();
    if (term16_st.cursor_row + 1U < TERM16_ROWS) {
        term16_st.cursor_row = (uint16_t)(term16_st.cursor_row + 1U);
        term16_st.offset = (uint16_t)((term16_st.cursor_row * TERM16_COLS + term16_st.cursor_col) * 2U);
        return;
    }
    if (term16_st.flags & TERM16_FLAG_SCROLL) {
        term16_scroll_up();
        term16_st.cursor_row = (uint16_t)(TERM16_ROWS - 1U);
    }
    term16_st.offset = (uint16_t)((term16_st.cursor_row * TERM16_COLS + term16_st.cursor_col) * 2U);
}

void term16_init(void) {
    uint16_t i;
    for (i = 0; i < TERM16_CELLS; i++) {
        term16_buf[i].ch = ' ';
        term16_buf[i].attr = 0x07U;
    }
    term16_st.segment = 0xB800U;
    term16_st.rows = TERM16_ROWS;
    term16_st.cols = TERM16_COLS;
    term16_st.flags = TERM16_FLAG_WRAP;
    term16_st.level = TERM16_LEVEL_INFO;
    term16_st.wraps = 0;
    term16_st.scrolls = 0;
    term16_st.status = TERM16_STATUS_OK;
    term16_min_level = TERM16_LEVEL_INFO;
    term16_hist_len = 0;
    term16_home();
}

uint16_t term16_rows(void) {
    return term16_st.rows;
}

uint16_t term16_cols(void) {
    return term16_st.cols;
}

uint16_t term16_cursor_row(void) {
    return term16_st.cursor_row;
}

uint16_t term16_cursor_col(void) {
    return term16_st.cursor_col;
}

uint16_t term16_flags(void) {
    return term16_st.flags;
}

uint16_t term16_level(void) {
    return term16_st.level;
}

uint16_t term16_wraps(void) {
    return term16_st.wraps;
}

uint16_t term16_scrolls(void) {
    return term16_st.scrolls;
}

uint16_t term16_status(void) {
    return term16_st.status;
}

uint16_t term16_segment(void) {
    return term16_st.segment;
}

uint16_t term16_offset(void) {
    return term16_st.offset;
}

int term16_set_flags(uint16_t flags) {
    if (!term16_priv_ok()) {
        return -1;
    }
    term16_st.flags = (uint16_t)(flags & (TERM16_FLAG_WRAP | TERM16_FLAG_SCROLL));
    term16_st.status = TERM16_STATUS_OK;
    return 0;
}

int term16_set_level(uint16_t level) {
    if (!term16_priv_ok()) {
        return -1;
    }
    if (level > TERM16_LEVEL_TRACE) {
        term16_st.status = TERM16_STATUS_RANGE;
        return -1;
    }
    term16_st.level = level;
    term16_st.status = TERM16_STATUS_OK;
    return 0;
}

int term16_offset_ok(uint16_t row, uint16_t col) {
    uint32_t idx;
    uint32_t off;
    if (row >= TERM16_ROWS || col >= TERM16_COLS) {
        return 0;
    }
    idx = (uint32_t)row * TERM16_COLS + col;
    if (idx >= TERM16_CELLS) {
        return 0;
    }
    off = idx * 2U;
    if (off > 0xFFFFU) {
        return 0;
    }
    return interrupt16_linear_ok(variant_segment_address(term16_st.segment, (uint16_t)off)) ? 1 : 0;
}

int term16_set_cursor(uint16_t row, uint16_t col) {
    if (!term16_priv_ok()) {
        return -1;
    }
    if (!term16_offset_ok(row, col)) {
        term16_st.status = TERM16_STATUS_RANGE;
        return -1;
    }
    term16_st.cursor_row = row;
    term16_st.cursor_col = col;
    term16_st.offset = (uint16_t)((row * TERM16_COLS + col) * 2U);
    (void)vid16_set_cursor(row, col);
    term16_st.status = TERM16_STATUS_OK;
    return 0;
}

int term16_clear(void) {
    uint16_t i;
    if (!term16_priv_ok()) {
        return -1;
    }
    for (i = 0; i < TERM16_CELLS; i++) {
        term16_buf[i].ch = ' ';
        term16_buf[i].attr = 0x07U;
    }
    term16_home();
    term16_st.wraps = 0;
    term16_st.scrolls = 0;
    (void)tty16_set_cols(TERM16_COLS);
    term16_st.status = TERM16_STATUS_OK;
    return 0;
}

int term16_put(uint16_t ch) {
    uint16_t attr;
    if (!term16_priv_ok()) {
        return -1;
    }
    if (ch == '\n') {
        term16_newline();
        term16_st.status = TERM16_STATUS_OK;
        return 0;
    }
    if (ch == '\r') {
        term16_st.cursor_col = term16_left();
        term16_st.offset = (uint16_t)((term16_st.cursor_row * TERM16_COLS + term16_st.cursor_col) * 2U);
        term16_st.status = TERM16_STATUS_OK;
        return 0;
    }
    if (ch == '\b') {
        if (term16_st.cursor_col > term16_left()) {
            term16_st.cursor_col = (uint16_t)(term16_st.cursor_col - 1U);
            term16_mark(term16_st.cursor_row, term16_st.cursor_col, ' ', 0x07U);
            term16_st.offset = (uint16_t)((term16_st.cursor_row * TERM16_COLS + term16_st.cursor_col) * 2U);
        }
        term16_st.status = TERM16_STATUS_OK;
        return 0;
    }
    if (ch == '\t') {
        uint16_t next = (uint16_t)(((term16_st.cursor_col / TERM16_TAB) + 1U) * TERM16_TAB);
        uint16_t right = term16_right();
        if (next >= right) {
            if (term16_st.flags & TERM16_FLAG_WRAP) {
                if (term16_st.wraps < 0xFFFFU) {
                    term16_st.wraps = (uint16_t)(term16_st.wraps + 1U);
                }
                term16_newline();
            } else if (right > term16_left()) {
                term16_st.cursor_col = (uint16_t)(right - 1U);
            }
        } else {
            while (term16_st.cursor_col < next) {
                term16_mark(term16_st.cursor_row, term16_st.cursor_col, ' ', 0x07U);
                term16_st.cursor_col = (uint16_t)(term16_st.cursor_col + 1U);
            }
        }
        term16_st.offset = (uint16_t)((term16_st.cursor_row * TERM16_COLS + term16_st.cursor_col) * 2U);
        term16_st.status = TERM16_STATUS_OK;
        return 0;
    }
    attr = (uint16_t)(0x0700U | (term16_st.level & 0x0FU));
    term16_mark(term16_st.cursor_row, term16_st.cursor_col, ch, attr);
    (void)vid16_set_cursor(term16_st.cursor_row, term16_st.cursor_col);
    if (term16_st.cursor_col + 1U < term16_right()) {
        term16_st.cursor_col = (uint16_t)(term16_st.cursor_col + 1U);
    } else if (term16_st.flags & TERM16_FLAG_WRAP) {
        if (term16_st.wraps < 0xFFFFU) {
            term16_st.wraps = (uint16_t)(term16_st.wraps + 1U);
        }
        term16_newline();
    }
    term16_st.offset = (uint16_t)((term16_st.cursor_row * TERM16_COLS + term16_st.cursor_col) * 2U);
    term16_st.status = TERM16_STATUS_OK;
    return 0;
}

uint16_t term16_tag(uint16_t level) {
    if (level == TERM16_LEVEL_INFO) {
        return 'I';
    }
    if (level == TERM16_LEVEL_DEBUG) {
        return 'D';
    }
    if (level == TERM16_LEVEL_WARN) {
        return 'W';
    }
    if (level == TERM16_LEVEL_ERROR) {
        return 'E';
    }
    if (level == TERM16_LEVEL_TRACE) {
        return 'T';
    }
    return '?';
}

int term16_set_filter(uint16_t min_level) {
    if (!term16_priv_ok()) {
        return -1;
    }
    if (min_level > TERM16_LEVEL_TRACE) {
        term16_st.status = TERM16_STATUS_RANGE;
        return -1;
    }
    term16_min_level = min_level;
    term16_st.status = TERM16_STATUS_OK;
    return 0;
}

uint16_t term16_filter(void) {
    return term16_min_level;
}

int term16_complete(uint16_t prefix, uint16_t *hits) {
    uint16_t i;
    uint16_t count = 0;
    if (!term16_priv_ok()) {
        return -1;
    }
    if (!hits) {
        term16_st.status = TERM16_STATUS_RANGE;
        return -1;
    }
    for (i = 0; i < TERM16_HINT_CAP; i++) {
        if (term16_catalog[i] == prefix) {
            count = (uint16_t)(count + 1U);
        }
    }
    *hits = count;
    term16_st.status = TERM16_STATUS_OK;
    return 0;
}

int term16_hist_push(uint16_t code) {
    if (!term16_priv_ok()) {
        return -1;
    }
    if (term16_hist_len < TERM16_HIST_CAP) {
        term16_hist[term16_hist_len] = code;
        term16_hist_len = (uint16_t)(term16_hist_len + 1U);
    } else {
        uint16_t i;
        for (i = 0; i + 1U < TERM16_HIST_CAP; i++) {
            term16_hist[i] = term16_hist[i + 1U];
        }
        term16_hist[TERM16_HIST_CAP - 1U] = code;
    }
    term16_st.status = TERM16_STATUS_OK;
    return 0;
}

uint16_t term16_hist_count(void) {
    return term16_hist_len;
}

uint16_t term16_hist_last(void) {
    if (term16_hist_len == 0U) {
        return 0;
    }
    return term16_hist[term16_hist_len - 1U];
}

uint16_t term16_table_pad(uint16_t width) {
    if (width == 0U) {
        return TERM16_TABLE_WIDTH;
    }
    if (width > TERM16_COLS) {
        return TERM16_COLS;
    }
    return width;
}

int term16_log(uint16_t level, uint16_t code) {
    uint16_t prefix;
    if (!term16_priv_ok()) {
        return -1;
    }
    if (level > TERM16_LEVEL_TRACE) {
        term16_st.status = TERM16_STATUS_RANGE;
        return -1;
    }
    if (level < term16_min_level) {
        term16_st.status = TERM16_STATUS_OK;
        return 0;
    }
    term16_st.level = level;
    prefix = term16_tag(level);
    if (term16_put(prefix) != 0) {
        return -1;
    }
    if (term16_put((uint16_t)('0' + (code % 10U))) != 0) {
        return -1;
    }
    term16_st.status = TERM16_STATUS_OK;
    return 0;
}

const struct term16_cell *term16_cell(uint16_t row, uint16_t col) {
    if (row >= TERM16_ROWS || col >= TERM16_COLS) {
        return 0;
    }
    return &term16_buf[row * TERM16_COLS + col];
}

const struct term16_state *term16_get(void) {
    return &term16_st;
}

int term16_self_test(void) {
    uint16_t i;
    const struct term16_cell *cell;
    term16_init();
    if (term16_set_flags(TERM16_FLAG_WRAP | TERM16_FLAG_SCROLL) != 0) {
        return -1;
    }
    if (term16_clear() != 0) {
        return -1;
    }
    {
        uint16_t width = (uint16_t)(term16_right() - term16_left());
        for (i = 0; i < width; i++) {
            if (term16_put('B') != 0) {
                return -1;
            }
        }
    }
    if (term16_wraps() != 1U || term16_cursor_row() != (uint16_t)(term16_top() + 1U) ||
        term16_cursor_col() != term16_left()) {
        return -1;
    }
    if (term16_log(TERM16_LEVEL_DEBUG, 2U) != 0 || term16_level() != TERM16_LEVEL_DEBUG) {
        return -1;
    }
    cell = term16_cell(term16_top(), term16_left());
    if (!cell || cell->ch != 'B') {
        return -1;
    }
    if (term16_set_cursor(TERM16_ROWS, 0U) == 0) {
        return -1;
    }
    {
        uint16_t hits = 0;
        if (term16_complete('t', &hits) != 0 || hits == 0U) {
            return -1;
        }
        if (term16_hist_push(hits) != 0 || term16_hist_count() == 0U) {
            return -1;
        }
        if (term16_table_pad(0U) != TERM16_TABLE_WIDTH) {
            return -1;
        }
        if (term16_set_filter(TERM16_LEVEL_INFO) != 0 || term16_tag(TERM16_LEVEL_TRACE) != 'T') {
            return -1;
        }
    }
    return 0;
}
