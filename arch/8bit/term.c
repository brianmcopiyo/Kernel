#include "term.h"
#include "priv.h"
#include "ipc.h"
#include "video.h"

static struct term8_cell term8_buf[TERM8_CELLS];
static uint8_t term8_row = 0;
static uint8_t term8_col = 0;
static uint8_t term8_flag = TERM8_FLAG_WRAP;
static uint8_t term8_lvl = TERM8_LEVEL_INFO;
static uint8_t term8_wrap_count = 0;
static uint8_t term8_scroll_count = 0;
static uint8_t term8_last_status = TERM8_STATUS_OK;
static uint8_t term8_min_level = TERM8_LEVEL_INFO;
static uint8_t term8_hist[TERM8_HIST_CAP];
static uint8_t term8_hist_len = 0;
static const uint8_t term8_catalog[TERM8_HINT_CAP] = {
    'r', 'l', 'a', 's', 'b', 'i', 'p', 'n', 'c', 'v', 'g', 't', 'h', 'w', 'e', 'o'
};

static int term8_priv_ok(void) {
    if (priv8_is_user() && !priv8_bank_allowed(5U)) {
        term8_last_status = TERM8_STATUS_DENIED;
        return 0;
    }
    return 1;
}

static void term8_mark(uint8_t row, uint8_t col, uint8_t ch, uint8_t attr) {
    uint8_t idx;
    if (row >= TERM8_ROWS || col >= TERM8_COLS) {
        return;
    }
    idx = (uint8_t)(row * TERM8_COLS + col);
    if (idx >= TERM8_CELLS) {
        return;
    }
    term8_buf[idx].ch = ch;
    term8_buf[idx].attr = attr;
}

static void term8_scroll_up(void) {
    uint8_t r;
    uint8_t c;
    for (r = 0; r + 1U < TERM8_ROWS; r++) {
        for (c = 0; c < TERM8_COLS; c++) {
            uint8_t dst = (uint8_t)(r * TERM8_COLS + c);
            uint8_t src = (uint8_t)((r + 1U) * TERM8_COLS + c);
            if (dst < TERM8_CELLS && src < TERM8_CELLS) {
                term8_buf[dst] = term8_buf[src];
            }
        }
    }
    for (c = 0; c < TERM8_COLS; c++) {
        term8_mark((uint8_t)(TERM8_ROWS - 1U), c, ' ', 0x07U);
    }
    if (term8_scroll_count < 255U) {
        term8_scroll_count = (uint8_t)(term8_scroll_count + 1U);
    }
}

static uint8_t term8_left(void) {
    return (TERM8_PAD_X < TERM8_COLS) ? TERM8_PAD_X : 0U;
}

static uint8_t term8_right(void) {
    uint8_t left = term8_left();
    if (TERM8_COLS > left + TERM8_PAD_X) {
        return (uint8_t)(TERM8_COLS - TERM8_PAD_X);
    }
    return TERM8_COLS;
}

static uint8_t term8_top(void) {
    return (TERM8_PAD_Y < TERM8_ROWS) ? TERM8_PAD_Y : 0U;
}

static void term8_home(void) {
    term8_row = term8_top();
    term8_col = term8_left();
}

static void term8_newline(void) {
    term8_col = term8_left();
    if (term8_row + 1U < TERM8_ROWS) {
        term8_row = (uint8_t)(term8_row + 1U);
        return;
    }
    if (term8_flag & TERM8_FLAG_SCROLL) {
        term8_scroll_up();
        term8_row = (uint8_t)(TERM8_ROWS - 1U);
    }
}

void term8_init(void) {
    uint8_t i;
    for (i = 0; i < TERM8_CELLS; i++) {
        term8_buf[i].ch = ' ';
        term8_buf[i].attr = 0x07U;
    }
    term8_home();
    term8_flag = TERM8_FLAG_WRAP;
    term8_lvl = TERM8_LEVEL_INFO;
    term8_wrap_count = 0;
    term8_scroll_count = 0;
    term8_last_status = TERM8_STATUS_OK;
    term8_min_level = TERM8_LEVEL_INFO;
    term8_hist_len = 0;
}

uint8_t term8_rows(void) {
    return TERM8_ROWS;
}

uint8_t term8_cols(void) {
    return TERM8_COLS;
}

uint8_t term8_cursor_row(void) {
    return term8_row;
}

uint8_t term8_cursor_col(void) {
    return term8_col;
}

uint8_t term8_flags(void) {
    return term8_flag;
}

uint8_t term8_level(void) {
    return term8_lvl;
}

uint8_t term8_wraps(void) {
    return term8_wrap_count;
}

uint8_t term8_scrolls(void) {
    return term8_scroll_count;
}

uint8_t term8_status(void) {
    return term8_last_status;
}

int term8_set_flags(uint8_t flags) {
    if (!term8_priv_ok()) {
        return -1;
    }
    term8_flag = (uint8_t)(flags & (TERM8_FLAG_WRAP | TERM8_FLAG_SCROLL));
    term8_last_status = TERM8_STATUS_OK;
    return 0;
}

int term8_set_level(uint8_t level) {
    if (!term8_priv_ok()) {
        return -1;
    }
    if (level > TERM8_LEVEL_ERROR) {
        term8_last_status = TERM8_STATUS_RANGE;
        return -1;
    }
    term8_lvl = level;
    term8_last_status = TERM8_STATUS_OK;
    return 0;
}

int term8_cursor_ok(uint8_t row, uint8_t col) {
    uint16_t idx;
    if (row >= TERM8_ROWS || col >= TERM8_COLS) {
        return 0;
    }
    idx = (uint16_t)row * TERM8_COLS + col;
    return (idx < TERM8_CELLS) ? 1 : 0;
}

int term8_set_cursor(uint8_t row, uint8_t col) {
    if (!term8_priv_ok()) {
        return -1;
    }
    if (!term8_cursor_ok(row, col)) {
        term8_last_status = TERM8_STATUS_RANGE;
        return -1;
    }
    term8_row = row;
    term8_col = col;
    (void)vid8_set_cursor(row, col);
    term8_last_status = TERM8_STATUS_OK;
    return 0;
}

int term8_clear(void) {
    uint8_t i;
    if (!term8_priv_ok()) {
        return -1;
    }
    for (i = 0; i < TERM8_CELLS; i++) {
        term8_buf[i].ch = ' ';
        term8_buf[i].attr = 0x07U;
    }
    term8_home();
    term8_wrap_count = 0;
    term8_scroll_count = 0;
    (void)con8_put('\n');
    (void)vid8_clear(0x07U);
    term8_last_status = TERM8_STATUS_OK;
    return 0;
}

int term8_put(uint8_t ch) {
    uint8_t attr;
    if (!term8_priv_ok()) {
        return -1;
    }
    (void)con8_put(ch);
    if (ch == '\n') {
        term8_newline();
        term8_last_status = TERM8_STATUS_OK;
        return 0;
    }
    if (ch == '\r') {
        term8_col = term8_left();
        term8_last_status = TERM8_STATUS_OK;
        return 0;
    }
    if (ch == '\b') {
        if (term8_col > term8_left()) {
            term8_col = (uint8_t)(term8_col - 1U);
            term8_mark(term8_row, term8_col, ' ', 0x07U);
        }
        term8_last_status = TERM8_STATUS_OK;
        return 0;
    }
    if (ch == '\t') {
        uint8_t next = (uint8_t)(((term8_col / TERM8_TAB) + 1U) * TERM8_TAB);
        uint8_t right = term8_right();
        if (next >= right) {
            if (term8_flag & TERM8_FLAG_WRAP) {
                if (term8_wrap_count < 255U) {
                    term8_wrap_count = (uint8_t)(term8_wrap_count + 1U);
                }
                term8_newline();
            } else if (right > term8_left()) {
                term8_col = (uint8_t)(right - 1U);
            }
        } else {
            while (term8_col < next) {
                term8_mark(term8_row, term8_col, ' ', 0x07U);
                term8_col = (uint8_t)(term8_col + 1U);
            }
        }
        term8_last_status = TERM8_STATUS_OK;
        return 0;
    }
    attr = (uint8_t)(0x10U | term8_lvl);
    term8_mark(term8_row, term8_col, ch, attr);
    (void)vid8_set_cursor(term8_row, term8_col);
    (void)vid8_put_glyph(ch, attr);
    if (term8_col + 1U < term8_right()) {
        term8_col = (uint8_t)(term8_col + 1U);
    } else if (term8_flag & TERM8_FLAG_WRAP) {
        if (term8_wrap_count < 255U) {
            term8_wrap_count = (uint8_t)(term8_wrap_count + 1U);
        }
        term8_newline();
    }
    term8_last_status = TERM8_STATUS_OK;
    return 0;
}

uint8_t term8_tag(uint8_t level) {
    if (level == TERM8_LEVEL_INFO) {
        return 'I';
    }
    if (level == TERM8_LEVEL_WARN) {
        return 'W';
    }
    if (level == TERM8_LEVEL_ERROR) {
        return 'E';
    }
    return '?';
}

int term8_set_filter(uint8_t min_level) {
    if (!term8_priv_ok()) {
        return -1;
    }
    if (min_level > TERM8_LEVEL_ERROR) {
        term8_last_status = TERM8_STATUS_RANGE;
        return -1;
    }
    term8_min_level = min_level;
    term8_last_status = TERM8_STATUS_OK;
    return 0;
}

uint8_t term8_filter(void) {
    return term8_min_level;
}

int term8_hint(uint8_t prefix, uint8_t *hits) {
    uint8_t i;
    uint8_t count = 0;
    if (!term8_priv_ok()) {
        return -1;
    }
    if (!hits) {
        term8_last_status = TERM8_STATUS_RANGE;
        return -1;
    }
    for (i = 0; i < TERM8_HINT_CAP; i++) {
        if (term8_catalog[i] == prefix) {
            count = (uint8_t)(count + 1U);
        }
    }
    *hits = count;
    term8_last_status = TERM8_STATUS_OK;
    return 0;
}

int term8_hist_push(uint8_t code) {
    if (!term8_priv_ok()) {
        return -1;
    }
    if (term8_hist_len > TERM8_HIST_CAP) {
        term8_hist_len = TERM8_HIST_CAP;
    }
    if (term8_hist_len < TERM8_HIST_CAP) {
        term8_hist[term8_hist_len] = code;
        term8_hist_len = (uint8_t)(term8_hist_len + 1U);
    } else {
        uint8_t i;
        for (i = 0; i + 1U < TERM8_HIST_CAP; i++) {
            term8_hist[i] = term8_hist[i + 1U];
        }
        term8_hist[TERM8_HIST_CAP - 1U] = code;
    }
    term8_last_status = TERM8_STATUS_OK;
    return 0;
}

uint8_t term8_hist_count(void) {
    return term8_hist_len;
}

uint8_t term8_hist_last(void) {
    if (term8_hist_len == 0U) {
        return 0;
    }
    return term8_hist[term8_hist_len - 1U];
}

int term8_log(uint8_t level, uint8_t code) {
    uint8_t prefix;
    if (!term8_priv_ok()) {
        return -1;
    }
    if (level > TERM8_LEVEL_ERROR) {
        term8_last_status = TERM8_STATUS_RANGE;
        return -1;
    }
    if (level < term8_min_level) {
        term8_last_status = TERM8_STATUS_OK;
        return 0;
    }
    term8_lvl = level;
    prefix = term8_tag(level);
    if (term8_put(prefix) != 0) {
        return -1;
    }
    if (term8_put((uint8_t)('0' + (code % 10U))) != 0) {
        return -1;
    }
    term8_last_status = TERM8_STATUS_OK;
    return 0;
}

const struct term8_cell *term8_cell(uint8_t row, uint8_t col) {
    if (row >= TERM8_ROWS || col >= TERM8_COLS) {
        return 0;
    }
    return &term8_buf[row * TERM8_COLS + col];
}

int term8_self_test(void) {
    const struct term8_cell *cell;
    uint8_t i;
    term8_init();
    if (term8_set_flags(TERM8_FLAG_WRAP | TERM8_FLAG_SCROLL) != 0) {
        return -1;
    }
    if (term8_clear() != 0) {
        return -1;
    }
    {
        uint8_t width = (uint8_t)(term8_right() - term8_left());
        for (i = 0; i < width; i++) {
            if (term8_put('A') != 0) {
                return -1;
            }
        }
    }
    if (term8_wraps() != 1U || term8_cursor_row() != (uint8_t)(term8_top() + 1U) ||
        term8_cursor_col() != term8_left()) {
        return -1;
    }
    if (term8_log(TERM8_LEVEL_WARN, 1U) != 0 || term8_level() != TERM8_LEVEL_WARN) {
        return -1;
    }
    {
        uint8_t hits = 0;
        if (term8_hint('t', &hits) != 0 || hits == 0U) {
            return -1;
        }
        if (term8_hist_push(hits) != 0 || term8_hist_count() == 0U) {
            return -1;
        }
        if (term8_set_filter(TERM8_LEVEL_INFO) != 0 || term8_filter() != TERM8_LEVEL_INFO) {
            return -1;
        }
        if (term8_tag(TERM8_LEVEL_INFO) != 'I' || term8_tag(TERM8_LEVEL_ERROR) != 'E') {
            return -1;
        }
    }
    cell = term8_cell(term8_top(), term8_left());
    if (!cell || cell->ch != 'A') {
        return -1;
    }
    if (term8_put('\b') != 0) {
        return -1;
    }
        if (term8_set_level(TERM8_LEVEL_ERROR + 1U) == 0) {
        return -1;
    }
    if (!term8_cursor_ok(term8_cursor_row(), term8_cursor_col()) ||
        term8_cursor_ok(TERM8_ROWS, 0U)) {
        return -1;
    }
    return 0;
}
