#include "video.h"
#include "priv.h"
#include "ipc.h"

static struct vid8_cell vid8_buf[VID8_CELLS];
static uint8_t vid8_cur_row = 0;
static uint8_t vid8_cur_col = 0;
static uint8_t vid8_pal = 0;
static uint8_t vid8_last_status = VID8_STATUS_OK;
static uint8_t glyph8_w = 8;
static uint8_t glyph8_h = 8;

static int vid8_priv_ok(void) {
    if (priv8_is_user() && !priv8_bank_allowed(4U)) {
        vid8_last_status = VID8_STATUS_DENIED;
        return 0;
    }
    return 1;
}

static uint8_t vid8_index(uint8_t row, uint8_t col) {
    return (uint8_t)(row * VID8_COLS + col);
}

void vid8_init(void) {
    uint8_t i;
    for (i = 0; i < VID8_CELLS; i++) {
        vid8_buf[i].ch = ' ';
        vid8_buf[i].attr = 0x07U;
    }
    vid8_cur_row = 0;
    vid8_cur_col = 0;
    vid8_pal = 0;
    vid8_last_status = VID8_STATUS_OK;
    glyph8_w = 8;
    glyph8_h = 8;
}

uint8_t vid8_rows(void) {
    return VID8_ROWS;
}

uint8_t vid8_cols(void) {
    return VID8_COLS;
}

uint8_t vid8_cursor_row(void) {
    return vid8_cur_row;
}

uint8_t vid8_cursor_col(void) {
    return vid8_cur_col;
}

uint8_t vid8_palette_index(void) {
    return vid8_pal;
}

uint8_t vid8_status(void) {
    return vid8_last_status;
}

int vid8_set_cursor(uint8_t row, uint8_t col) {
    if (!vid8_priv_ok()) {
        return -1;
    }
    if (row >= VID8_ROWS || col >= VID8_COLS) {
        vid8_last_status = VID8_STATUS_RANGE;
        return -1;
    }
    vid8_cur_row = row;
    vid8_cur_col = col;
    vid8_last_status = VID8_STATUS_OK;
    return 0;
}

int vid8_set_palette(uint8_t index) {
    if (!vid8_priv_ok()) {
        return -1;
    }
    if (index >= VID8_PALETTE_CAP) {
        vid8_last_status = VID8_STATUS_RANGE;
        return -1;
    }
    vid8_pal = index;
    vid8_last_status = VID8_STATUS_OK;
    return 0;
}

int vid8_put_glyph(uint8_t ch, uint8_t attr) {
    uint8_t index;
    if (!vid8_priv_ok()) {
        return -1;
    }
    index = vid8_index(vid8_cur_row, vid8_cur_col);
    vid8_buf[index].ch = ch;
    vid8_buf[index].attr = attr;
    if (vid8_cur_col + 1U < VID8_COLS) {
        vid8_cur_col = (uint8_t)(vid8_cur_col + 1U);
    } else if (vid8_cur_row + 1U < VID8_ROWS) {
        vid8_cur_row = (uint8_t)(vid8_cur_row + 1U);
        vid8_cur_col = 0;
    } else {
        vid8_last_status = VID8_STATUS_FULL;
        return -1;
    }
    (void)con8_put(ch);
    vid8_last_status = VID8_STATUS_OK;
    return 0;
}

int vid8_clear(uint8_t attr) {
    uint8_t i;
    if (!vid8_priv_ok()) {
        return -1;
    }
    for (i = 0; i < VID8_CELLS; i++) {
        vid8_buf[i].ch = ' ';
        vid8_buf[i].attr = attr;
    }
    vid8_cur_row = 0;
    vid8_cur_col = 0;
    vid8_last_status = VID8_STATUS_OK;
    return 0;
}

const struct vid8_cell *vid8_cell(uint8_t row, uint8_t col) {
    if (row >= VID8_ROWS || col >= VID8_COLS) {
        return 0;
    }
    return &vid8_buf[vid8_index(row, col)];
}

uint8_t glyph8_width(void) {
    return glyph8_w;
}

uint8_t glyph8_height(void) {
    return glyph8_h;
}

int glyph8_set_size(uint8_t width, uint8_t height) {
    if (!vid8_priv_ok()) {
        return -1;
    }
    if (width == 0U || height == 0U || width > 16U || height > 16U) {
        vid8_last_status = VID8_STATUS_RANGE;
        return -1;
    }
    glyph8_w = width;
    glyph8_h = height;
    vid8_last_status = VID8_STATUS_OK;
    return 0;
}

int vid8_self_test(void) {
    const struct vid8_cell *cell;
    vid8_init();
    if (vid8_set_cursor(1U, 2U) != 0 || vid8_cursor_row() != 1U || vid8_cursor_col() != 2U) {
        return -1;
    }
    if (vid8_set_palette(3U) != 0 || vid8_palette_index() != 3U) {
        return -1;
    }
    if (vid8_put_glyph('A', 0x1FU) != 0) {
        return -1;
    }
    cell = vid8_cell(1U, 2U);
    if (!cell || cell->ch != 'A' || cell->attr != 0x1FU) {
        return -1;
    }
    if (glyph8_set_size(8U, 8U) != 0 || glyph8_width() != 8U) {
        return -1;
    }
    if (vid8_set_cursor(VID8_ROWS, 0U) == 0) {
        return -1;
    }
    return 0;
}
