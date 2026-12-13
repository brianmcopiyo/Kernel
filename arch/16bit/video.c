#include "video.h"
#include "priv.h"
#include "interrupt.h"
#include "ipc.h"

static struct vid16_desc vid16_state;
static uint16_t vid16_last_status = VID16_STATUS_OK;
static struct type16_metrics type16_m;

static void type16_recompute(void) {
    type16_m.char_adv16 = variant_offset16_add_sat(type16_m.glyph_w, type16_m.char_gap16);
    if (type16_m.word_adv16 < type16_m.char_adv16) {
        type16_m.word_adv16 = type16_m.char_adv16;
    }
    if (type16_m.line_adv16 < type16_m.glyph_h) {
        type16_m.line_adv16 = type16_m.glyph_h;
    }
}

void vid16_init(void) {
    vid16_state.segment = 0xB800U;
    vid16_state.offset = 0x0000U;
    vid16_state.rows = 25U;
    vid16_state.cols = 80U;
    vid16_state.mode = VID16_MODE_TEXT80;
    vid16_state.attribute = 0x07U;
    vid16_state.page = 0U;
    vid16_state.cursor_row = 0U;
    vid16_state.cursor_col = 0U;
    vid16_last_status = VID16_STATUS_OK;
    type16_m.glyph_w = 8U;
    type16_m.glyph_h = 8U;
    type16_m.char_gap16 = TYPE16_GAP_DEFAULT;
    type16_m.word_adv16 = TYPE16_WORD_DEFAULT;
    type16_m.line_adv16 = TYPE16_LINE_DEFAULT;
    type16_m.margin_x16 = TYPE16_MARGIN_X_DEFAULT;
    type16_m.margin_y16 = TYPE16_MARGIN_Y_DEFAULT;
    type16_recompute();
}

uint16_t vid16_rows(void) {
    return vid16_state.rows;
}

uint16_t vid16_cols(void) {
    return vid16_state.cols;
}

uint16_t vid16_mode(void) {
    return vid16_state.mode;
}

uint16_t vid16_page(void) {
    return vid16_state.page;
}

uint16_t vid16_cursor_row(void) {
    return vid16_state.cursor_row;
}

uint16_t vid16_cursor_col(void) {
    return vid16_state.cursor_col;
}

uint16_t vid16_attribute(void) {
    return vid16_state.attribute;
}

uint16_t vid16_status(void) {
    return vid16_last_status;
}

int vid16_range_ok(uint16_t segment, uint16_t offset, uint16_t bytes) {
    uint32_t linear;
    uint32_t end;
    if (bytes == 0U) {
        return 0;
    }
    if (!variant_segment_fits(segment, offset)) {
        return 0;
    }
    linear = variant_segment_address(segment, offset);
    end = linear + (uint32_t)bytes;
    if (linear > VID16_ADDR_LIMIT || end < linear || end - 1U > VID16_ADDR_LIMIT) {
        return 0;
    }
    if (!interrupt16_linear_ok(linear) || !interrupt16_linear_ok(end - 1U)) {
        return 0;
    }
    return 1;
}

int vid16_set_mode(uint16_t mode) {
    uint16_t rows;
    uint16_t cols;
    uint16_t segment;
    if (priv16_is_user()) {
        vid16_last_status = VID16_STATUS_DENIED;
        return -1;
    }
    if (mode != VID16_MODE_TEXT40 && mode != VID16_MODE_TEXT80 && mode != VID16_MODE_CGA) {
        vid16_last_status = VID16_STATUS_BADMODE;
        return -1;
    }
    if (mode == VID16_MODE_TEXT40) {
        cols = 40U;
        rows = 25U;
        segment = 0xB800U;
    } else if (mode == VID16_MODE_TEXT80) {
        cols = 80U;
        rows = 25U;
        segment = 0xB800U;
    } else {
        cols = 320U;
        rows = 200U;
        segment = 0xB800U;
    }
    if (!vid16_range_ok(segment, 0U, 2U)) {
        vid16_last_status = VID16_STATUS_RANGE;
        return -1;
    }
    vid16_state.mode = mode;
    vid16_state.cols = cols;
    vid16_state.rows = rows;
    vid16_state.segment = segment;
    vid16_state.offset = 0U;
    vid16_state.cursor_row = 0U;
    vid16_state.cursor_col = 0U;
    (void)tty16_set_cols(vid16_state.cols > 132U ? 80U : vid16_state.cols);
    vid16_last_status = VID16_STATUS_OK;
    return 0;
}

int vid16_set_page(uint16_t page) {
    uint16_t page_bytes;
    if (priv16_is_user()) {
        vid16_last_status = VID16_STATUS_DENIED;
        return -1;
    }
    if (page >= VID16_PAGE_CAP) {
        vid16_last_status = VID16_STATUS_RANGE;
        return -1;
    }
    page_bytes = (uint16_t)(vid16_state.rows * vid16_state.cols * 2U);
    if (vid16_state.mode == VID16_MODE_CGA) {
        page_bytes = 16000U;
    }
    if (!vid16_range_ok(vid16_state.segment, (uint16_t)(page * page_bytes), 2U)) {
        vid16_last_status = VID16_STATUS_RANGE;
        return -1;
    }
    vid16_state.page = page;
    vid16_state.offset = (uint16_t)(page * page_bytes);
    vid16_last_status = VID16_STATUS_OK;
    return 0;
}

int vid16_set_cursor(uint16_t row, uint16_t col) {
    if (priv16_is_user()) {
        vid16_last_status = VID16_STATUS_DENIED;
        return -1;
    }
    if (row >= vid16_state.rows || col >= vid16_state.cols) {
        vid16_last_status = VID16_STATUS_RANGE;
        return -1;
    }
    vid16_state.cursor_row = row;
    vid16_state.cursor_col = col;
    vid16_last_status = VID16_STATUS_OK;
    return 0;
}

int vid16_set_attribute(uint16_t attr) {
    if (priv16_is_user()) {
        vid16_last_status = VID16_STATUS_DENIED;
        return -1;
    }
    vid16_state.attribute = (uint16_t)(attr & 0xFFU);
    vid16_last_status = VID16_STATUS_OK;
    return 0;
}

int vid16_write_char(uint16_t ch) {
    uint16_t cell_off;
    if (priv16_is_user()) {
        vid16_last_status = VID16_STATUS_DENIED;
        return -1;
    }
    if (vid16_state.cursor_row >= vid16_state.rows || vid16_state.cursor_col >= vid16_state.cols) {
        vid16_last_status = VID16_STATUS_RANGE;
        return -1;
    }
    cell_off = variant_offset16_add_sat(vid16_state.offset,
        variant_offset16_add_sat(
            (uint16_t)(vid16_state.cursor_row * vid16_state.cols + vid16_state.cursor_col),
            (uint16_t)(vid16_state.cursor_row * vid16_state.cols + vid16_state.cursor_col)));
    if (!vid16_range_ok(vid16_state.segment, cell_off, 2U)) {
        vid16_last_status = VID16_STATUS_RANGE;
        return -1;
    }
    if (type16_advance_cursor(ch) != 0) {
        return -1;
    }
    vid16_last_status = VID16_STATUS_OK;
    return 0;
}

const struct vid16_desc *vid16_get(void) {
    return &vid16_state;
}

int mode16_set(uint16_t mode) {
    return vid16_set_mode(mode);
}

uint16_t mode16_get(void) {
    return vid16_state.mode;
}

uint16_t type16_glyph_w(void) {
    return type16_m.glyph_w;
}

uint16_t type16_glyph_h(void) {
    return type16_m.glyph_h;
}

uint16_t type16_char_adv(void) {
    return type16_m.char_adv16;
}

uint16_t type16_char_gap(void) {
    return type16_m.char_gap16;
}

uint16_t type16_word_adv(void) {
    return type16_m.word_adv16;
}

uint16_t type16_line_adv(void) {
    return type16_m.line_adv16;
}

uint16_t type16_margin_x(void) {
    return type16_m.margin_x16;
}

uint16_t type16_margin_y(void) {
    return type16_m.margin_y16;
}

int type16_set_glyph(uint16_t width, uint16_t height) {
    if (priv16_is_user()) {
        vid16_last_status = VID16_STATUS_DENIED;
        return -1;
    }
    if (width == 0U || height == 0U || width > 16U || height > 16U) {
        vid16_last_status = VID16_STATUS_RANGE;
        return -1;
    }
    type16_m.glyph_w = width;
    type16_m.glyph_h = height;
    type16_recompute();
    vid16_last_status = VID16_STATUS_OK;
    return 0;
}

int type16_set_spacing(uint16_t char_gap, uint16_t word_adv, uint16_t line_adv) {
    uint16_t next_adv;
    if (priv16_is_user()) {
        vid16_last_status = VID16_STATUS_DENIED;
        return -1;
    }
    next_adv = (uint16_t)(type16_m.glyph_w + char_gap);
    if (line_adv < type16_m.glyph_h || word_adv <= next_adv) {
        vid16_last_status = VID16_STATUS_RANGE;
        return -1;
    }
    if (((uint32_t)next_adv << 4) > VID16_ADDR_LIMIT || ((uint32_t)line_adv << 4) > VID16_ADDR_LIMIT) {
        vid16_last_status = VID16_STATUS_RANGE;
        return -1;
    }
    type16_m.char_gap16 = char_gap;
    type16_m.word_adv16 = word_adv;
    type16_m.line_adv16 = line_adv;
    type16_recompute();
    vid16_last_status = VID16_STATUS_OK;
    return 0;
}

int type16_set_margin(uint16_t margin_x, uint16_t margin_y) {
    if (priv16_is_user()) {
        vid16_last_status = VID16_STATUS_DENIED;
        return -1;
    }
    if (((uint32_t)margin_x << 4) > VID16_ADDR_LIMIT || ((uint32_t)margin_y << 4) > VID16_ADDR_LIMIT) {
        vid16_last_status = VID16_STATUS_RANGE;
        return -1;
    }
    type16_m.margin_x16 = margin_x;
    type16_m.margin_y16 = margin_y;
    vid16_last_status = VID16_STATUS_OK;
    return 0;
}

int type16_advance_cursor(uint16_t ch) {
    uint16_t step;
    if (priv16_is_user()) {
        vid16_last_status = VID16_STATUS_DENIED;
        return -1;
    }
    step = (ch == (uint16_t)' ') ? 1U : 1U;
    (void)step;
    if (ch == (uint16_t)'\n') {
        if (vid16_state.cursor_row + 1U < vid16_state.rows) {
            vid16_state.cursor_row = (uint16_t)(vid16_state.cursor_row + 1U);
            vid16_state.cursor_col = 0U;
        }
        vid16_last_status = VID16_STATUS_OK;
        return 0;
    }
    if (vid16_state.cursor_col + 1U < vid16_state.cols) {
        vid16_state.cursor_col = (uint16_t)(vid16_state.cursor_col + 1U);
    } else if (vid16_state.cursor_row + 1U < vid16_state.rows) {
        vid16_state.cursor_row = (uint16_t)(vid16_state.cursor_row + 1U);
        vid16_state.cursor_col = 0U;
    }
    vid16_last_status = VID16_STATUS_OK;
    return 0;
}

const struct type16_metrics *type16_get(void) {
    return &type16_m;
}

int vid16_self_test(void) {
    vid16_init();
    if (!vid16_range_ok(0xB800U, 0x0000U, 160U)) {
        return -1;
    }
    if (vid16_range_ok(0xFFFFU, 0xFFF0U, 32U)) {
        return -1;
    }
    if (vid16_set_mode(VID16_MODE_TEXT80) != 0 || vid16_cols() != 80U) {
        return -1;
    }
    if (vid16_set_page(0U) != 0 || vid16_set_cursor(1U, 2U) != 0) {
        return -1;
    }
    if (vid16_cursor_row() != 1U || vid16_cursor_col() != 2U) {
        return -1;
    }
    if (mode16_set(VID16_MODE_TEXT40) != 0 || mode16_get() != VID16_MODE_TEXT40) {
        return -1;
    }
    if (type16_set_glyph(8U, 8U) != 0 ||
        type16_set_spacing(TYPE16_GAP_DEFAULT, TYPE16_WORD_DEFAULT, TYPE16_LINE_DEFAULT) != 0) {
        return -1;
    }
    if (type16_char_adv() != (uint16_t)(8U + TYPE16_GAP_DEFAULT) || type16_line_adv() != TYPE16_LINE_DEFAULT) {
        return -1;
    }
    if (type16_set_margin(TYPE16_MARGIN_X_DEFAULT, TYPE16_MARGIN_Y_DEFAULT) != 0 ||
        type16_margin_x() != TYPE16_MARGIN_X_DEFAULT) {
        return -1;
    }
    if (vid16_set_mode(9U) == 0) {
        return -1;
    }
    return 0;
}
