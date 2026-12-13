#include "video.h"
#include "priv.h"
#include "ipc.h"

static struct vid8_cell vid8_buf[VID8_CELLS];
static uint8_t vid8_cur_row = 0;
static uint8_t vid8_cur_col = 0;
static uint8_t vid8_pal = 0;
static uint8_t vid8_last_status = VID8_STATUS_OK;
static struct type8_metrics type8_m;

static int vid8_priv_ok(void) {
    if (priv8_is_user() && !priv8_bank_allowed(4U)) {
        vid8_last_status = VID8_STATUS_DENIED;
        return 0;
    }
    return 1;
}

static void type8_recompute(void) {
    type8_m.char_step8 = variant_add8_sat(type8_m.glyph_w, type8_m.char_gap8);
    type8_m.stride8 = variant_mul8_sat(VID8_COLS, type8_m.char_step8);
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
    type8_m.glyph_w = 8;
    type8_m.glyph_h = 8;
    type8_m.char_gap8 = TYPE8_GAP_DEFAULT;
    type8_m.word_gap8 = TYPE8_WORD_DEFAULT;
    type8_m.line_step8 = TYPE8_LINE_DEFAULT;
    type8_m.origin_x8 = TYPE8_ORIGIN_X_DEFAULT;
    type8_m.origin_y8 = TYPE8_ORIGIN_Y_DEFAULT;
    type8_recompute();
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

uint8_t vid8_cell_index(uint8_t row, uint8_t col) {
    if (row >= VID8_ROWS || col >= VID8_COLS) {
        return 0xFFU;
    }
    return (uint8_t)(row * VID8_COLS + col);
}

uint8_t vid8_cell_offset(uint8_t row, uint8_t col) {
    uint8_t index = vid8_cell_index(row, col);
    if (index == 0xFFU) {
        return 0xFFU;
    }
    return (uint8_t)(index * VID8_CELL_BYTES);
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
    index = vid8_cell_index(vid8_cur_row, vid8_cur_col);
    if (index == 0xFFU) {
        vid8_last_status = VID8_STATUS_RANGE;
        return -1;
    }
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
    uint8_t index = vid8_cell_index(row, col);
    if (index == 0xFFU) {
        return 0;
    }
    return &vid8_buf[index];
}

uint8_t glyph8_width(void) {
    return type8_m.glyph_w;
}

uint8_t glyph8_height(void) {
    return type8_m.glyph_h;
}

int glyph8_set_size(uint8_t width, uint8_t height) {
    if (!vid8_priv_ok()) {
        return -1;
    }
    if (width == 0U || height == 0U || width > 16U || height > 16U) {
        vid8_last_status = VID8_STATUS_RANGE;
        return -1;
    }
    type8_m.glyph_w = width;
    type8_m.glyph_h = height;
    if (type8_m.line_step8 < height) {
        type8_m.line_step8 = height;
    }
    type8_recompute();
    vid8_last_status = VID8_STATUS_OK;
    return 0;
}

uint8_t type8_char_gap(void) {
    return type8_m.char_gap8;
}

uint8_t type8_word_gap(void) {
    return type8_m.word_gap8;
}

uint8_t type8_line_step(void) {
    return type8_m.line_step8;
}

uint8_t type8_origin_x(void) {
    return type8_m.origin_x8;
}

uint8_t type8_origin_y(void) {
    return type8_m.origin_y8;
}

uint8_t type8_char_step(void) {
    return type8_m.char_step8;
}

uint8_t type8_stride(void) {
    return type8_m.stride8;
}

int type8_set_spacing(uint8_t char_gap, uint8_t word_gap, uint8_t line_step) {
    if (!vid8_priv_ok()) {
        return -1;
    }
    if (line_step < type8_m.glyph_h || word_gap <= char_gap) {
        vid8_last_status = VID8_STATUS_RANGE;
        return -1;
    }
    type8_m.char_gap8 = char_gap;
    type8_m.word_gap8 = word_gap;
    type8_m.line_step8 = line_step;
    type8_recompute();
    vid8_last_status = VID8_STATUS_OK;
    return 0;
}

int type8_set_origin(uint8_t origin_x, uint8_t origin_y) {
    if (!vid8_priv_ok()) {
        return -1;
    }
    if (origin_x >= VID8_COLS || origin_y >= VID8_ROWS) {
        vid8_last_status = VID8_STATUS_RANGE;
        return -1;
    }
    type8_m.origin_x8 = origin_x;
    type8_m.origin_y8 = origin_y;
    vid8_last_status = VID8_STATUS_OK;
    return 0;
}

const struct type8_metrics *type8_get(void) {
    return &type8_m;
}

int vid8_self_test(void) {
    const struct vid8_cell *cell;
    vid8_init();
    if (vid8_set_cursor(1U, 2U) != 0 || vid8_cursor_row() != 1U || vid8_cursor_col() != 2U) {
        return -1;
    }
    if (vid8_cell_index(1U, 2U) != (uint8_t)(1U * VID8_COLS + 2U)) {
        return -1;
    }
    if (vid8_cell_offset(1U, 2U) != (uint8_t)(vid8_cell_index(1U, 2U) * VID8_CELL_BYTES)) {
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
    if (type8_set_spacing(TYPE8_GAP_DEFAULT, TYPE8_WORD_DEFAULT, TYPE8_LINE_DEFAULT) != 0 ||
        type8_char_step() != (uint8_t)(8U + TYPE8_GAP_DEFAULT) ||
        type8_stride() != (uint8_t)(VID8_COLS * (8U + TYPE8_GAP_DEFAULT))) {
        return -1;
    }
    if (type8_set_origin(TYPE8_ORIGIN_X_DEFAULT, TYPE8_ORIGIN_Y_DEFAULT) != 0 ||
        type8_origin_x() != TYPE8_ORIGIN_X_DEFAULT) {
        return -1;
    }
    if (type8_set_origin(VID8_COLS, 0U) == 0) {
        return -1;
    }
    if (vid8_set_cursor(VID8_ROWS, 0U) == 0) {
        return -1;
    }
    return 0;
}
