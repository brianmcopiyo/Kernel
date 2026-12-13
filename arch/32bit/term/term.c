#include "term.h"
#include "priv.h"
#include "ipc.h"
#include "video.h"

static struct term32_cell term32_buf[TERM32_CELLS];
static uint8_t term32_dirty[TERM32_ROWS];
static struct term32_log_entry term32_log_ring[TERM32_LOG_CAP];
static struct term32_state term32_st;

static int term32_priv_ok(void) {
    if (priv32_is_user()) {
        term32_st.status = TERM32_STATUS_DENIED;
        return 0;
    }
    return 1;
}

static void term32_mark_dirty(uint32_t row) {
    if (row < TERM32_ROWS && !term32_dirty[row]) {
        term32_dirty[row] = 1U;
        term32_st.dirty_rows = (uint32_t)(term32_st.dirty_rows + 1U);
    }
}

static void term32_mark(uint32_t row, uint32_t col, uint32_t ch, uint32_t attr) {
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

static void term32_scroll_up(void) {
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

static uint32_t term32_left(void) {
    return (TERM32_PAD_X < TERM32_COLS) ? TERM32_PAD_X : 0U;
}

static uint32_t term32_right(void) {
    uint32_t left = term32_left();
    if (TERM32_COLS > left + TERM32_PAD_X) {
        return (uint32_t)(TERM32_COLS - TERM32_PAD_X);
    }
    return TERM32_COLS;
}

static uint32_t term32_top(void) {
    return (TERM32_PAD_Y < TERM32_ROWS) ? TERM32_PAD_Y : 0U;
}

static void term32_home(void) {
    term32_st.cursor_row = term32_top();
    term32_st.cursor_col = term32_left();
}

static void term32_newline(void) {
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

int term32_put(uint32_t ch) {
    uint32_t attr;
    if (!term32_priv_ok()) {
        return -1;
    }
    if (ch == '\n') {
        term32_newline();
        term32_st.status = TERM32_STATUS_OK;
        return 0;
    }
    if (ch == '\r') {
        term32_st.cursor_col = term32_left();
        term32_st.status = TERM32_STATUS_OK;
        return 0;
    }
    if (ch == '\b') {
        if (term32_st.cursor_col > term32_left()) {
            term32_st.cursor_col = (uint32_t)(term32_st.cursor_col - 1U);
            term32_mark(term32_st.cursor_row, term32_st.cursor_col, ' ',
                        (term32_st.bg << 16) | (term32_st.fg & 0xFFFFU));
        }
        term32_st.status = TERM32_STATUS_OK;
        return 0;
    }
    if (ch == '\t') {
        uint32_t next = ((term32_st.cursor_col / TERM32_TAB) + 1U) * TERM32_TAB;
        uint32_t right = term32_right();
        if (next >= right) {
            if (term32_st.flags & TERM32_FLAG_WRAP) {
                if (term32_st.wraps < 0xFFFFFFFFU) {
                    term32_st.wraps = (uint32_t)(term32_st.wraps + 1U);
                }
                term32_newline();
            } else if (right > term32_left()) {
                term32_st.cursor_col = right - 1U;
            }
        } else {
            while (term32_st.cursor_col < next) {
                term32_mark(term32_st.cursor_row, term32_st.cursor_col, ' ',
                            (term32_st.bg << 16) | (term32_st.fg & 0xFFFFU));
                term32_st.cursor_col = (uint32_t)(term32_st.cursor_col + 1U);
            }
        }
        term32_st.status = TERM32_STATUS_OK;
        return 0;
    }
    attr = (term32_st.bg << 16) | ((term32_st.fg & 0xFFFFU) | ((term32_st.flags & TERM32_FLAG_ANSI) ? 0x100U : 0U));
    term32_mark(term32_st.cursor_row, term32_st.cursor_col, ch, attr);
    (void)gpu32_set_cursor(term32_st.cursor_row, term32_st.cursor_col);
    if (term32_st.cursor_col + 1U < term32_right()) {
        term32_st.cursor_col = (uint32_t)(term32_st.cursor_col + 1U);
    } else if (term32_st.flags & TERM32_FLAG_WRAP) {
        if (term32_st.wraps < 0xFFFFFFFFU) {
            term32_st.wraps = (uint32_t)(term32_st.wraps + 1U);
        }
        term32_newline();
    }
    term32_st.status = TERM32_STATUS_OK;
    return 0;
}

uint32_t term32_tag(uint32_t level) {
    if (level == TERM32_LEVEL_INFO) {
        return 'I';
    }
    if (level == TERM32_LEVEL_DEBUG) {
        return 'D';
    }
    if (level == TERM32_LEVEL_WARN) {
        return 'W';
    }
    if (level == TERM32_LEVEL_ERROR) {
        return 'E';
    }
    if (level == TERM32_LEVEL_TRACE) {
        return 'T';
    }
    if (level == TERM32_LEVEL_SUCCESS) {
        return 'S';
    }
    if (level == TERM32_LEVEL_FATAL) {
        return 'F';
    }
    return '?';
}

int term32_set_filter(uint32_t min_level) {
    if (!term32_priv_ok()) {
        return -1;
    }
    if (min_level > TERM32_LEVEL_FATAL) {
        term32_st.status = TERM32_STATUS_RANGE;
        return -1;
    }
    term32_st.filter = min_level;
    term32_st.status = TERM32_STATUS_OK;
    return 0;
}

uint32_t term32_filter(void) {
    return term32_st.filter;
}

int term32_search(uint32_t code, uint32_t *hits) {
    uint32_t i;
    uint32_t count = 0;
    if (!term32_priv_ok()) {
        return -1;
    }
    if (!hits) {
        term32_st.status = TERM32_STATUS_RANGE;
        return -1;
    }
    for (i = 0; i < TERM32_LOG_CAP; i++) {
        if (term32_log_ring[i].used && term32_log_ring[i].code == code) {
            count = count + 1U;
        }
    }
    *hits = count;
    term32_st.status = TERM32_STATUS_OK;
    return 0;
}

int term32_set_theme(uint32_t theme) {
    if (!term32_priv_ok()) {
        return -1;
    }
    if (theme > TERM32_THEME_GREEN) {
        term32_st.status = TERM32_STATUS_RANGE;
        return -1;
    }
    term32_st.theme = theme;
    if (theme == TERM32_THEME_AMBER) {
        term32_st.fg = 14U;
    } else if (theme == TERM32_THEME_GREEN) {
        term32_st.fg = 10U;
    } else {
        term32_st.fg = 7U;
    }
    term32_st.status = TERM32_STATUS_OK;
    return 0;
}

uint32_t term32_theme(void) {
    return term32_st.theme;
}

uint32_t term32_table_pad(uint32_t width) {
    if (width == 0U) {
        return TERM32_TABLE_WIDTH;
    }
    if (width > TERM32_COLS) {
        return TERM32_COLS;
    }
    return width;
}

uint32_t term32_progress(uint32_t percent) {
    if (percent > 100U) {
        return 100U;
    }
    return percent;
}

int term32_log(uint32_t level, uint32_t code) {
    uint32_t idx;
    uint32_t prefix;
    if (!term32_priv_ok()) {
        return -1;
    }
    if (level > TERM32_LEVEL_FATAL) {
        term32_st.status = TERM32_STATUS_RANGE;
        return -1;
    }
    if (level < term32_st.filter) {
        term32_st.status = TERM32_STATUS_OK;
        return 0;
    }
    term32_st.level = level;
    term32_st.log_seq = (uint32_t)(term32_st.log_seq + 1U);
    idx = (term32_st.log_seq - 1U) % TERM32_LOG_CAP;
    term32_log_ring[idx].level = level;
    term32_log_ring[idx].code = code;
    term32_log_ring[idx].stamp = term32_st.log_seq;
    term32_log_ring[idx].used = 1U;
    if (term32_st.log_count < TERM32_LOG_CAP) {
        term32_st.log_count = (uint32_t)(term32_st.log_count + 1U);
    }
    prefix = term32_tag(level);
    if (term32_put(prefix) != 0) {
        return -1;
    }
    if (term32_put((uint32_t)('0' + (code % 10U))) != 0) {
        return -1;
    }
    term32_st.status = TERM32_STATUS_OK;
    return 0;
}

int term32_row_dirty(uint32_t row) {
    if (row >= TERM32_ROWS) {
        return 0;
    }
    return term32_dirty[row] ? 1 : 0;
}

const struct term32_cell *term32_cell(uint32_t row, uint32_t col) {
    if (row >= TERM32_ROWS || col >= TERM32_COLS) {
        return 0;
    }
    return &term32_buf[row * TERM32_COLS + col];
}

const struct term32_log_entry *term32_log_get(uint32_t index) {
    if (index >= TERM32_LOG_CAP || !term32_log_ring[index].used) {
        return 0;
    }
    return &term32_log_ring[index];
}

const struct term32_state *term32_get(void) {
    return &term32_st;
}

int term32_self_test(void) {
    uint32_t i;
    const struct term32_log_entry *entry;
    term32_init();
    if (term32_set_flags(TERM32_FLAG_WRAP | TERM32_FLAG_SCROLL | TERM32_FLAG_ANSI) != 0) {
        return -1;
    }
    if (term32_set_color(7U, 0U) != 0 || term32_clear() != 0) {
        return -1;
    }
    {
        uint32_t width = (uint32_t)(term32_right() - term32_left());
        for (i = 0; i < width; i++) {
            if (term32_put('C') != 0) {
                return -1;
            }
        }
    }
    if (term32_wraps() != 1U || term32_dirty_rows() == 0U) {
        return -1;
    }
    if (term32_log(TERM32_LEVEL_ERROR, 3U) != 0 || term32_log_count() != 1U) {
        return -1;
    }
    entry = term32_log_get(0U);
    if (!entry || entry->level != TERM32_LEVEL_ERROR || entry->code != 3U) {
        return -1;
    }
    if (term32_cell(term32_top(), term32_left())->ch != 'C') {
        return -1;
    }
    if (term32_set_cursor(TERM32_ROWS, 0U) == 0) {
        return -1;
    }
    {
        uint32_t hits = 0;
        if (term32_search(3U, &hits) != 0 || hits == 0U) {
            return -1;
        }
        if (term32_set_theme(TERM32_THEME_DEFAULT) != 0 || term32_progress(150U) != 100U) {
            return -1;
        }
        if (term32_table_pad(0U) != TERM32_TABLE_WIDTH || term32_tag(TERM32_LEVEL_FATAL) != 'F') {
            return -1;
        }
        if (term32_set_filter(TERM32_LEVEL_INFO) != 0) {
            return -1;
        }
    }
    return 0;
}
