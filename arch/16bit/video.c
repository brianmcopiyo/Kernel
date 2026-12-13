#include "video.h"
#include "priv.h"
#include "interrupt.h"
#include "ipc.h"

static struct vid16_desc vid16_state;
static uint16_t vid16_last_status = VID16_STATUS_OK;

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
    linear = ((uint32_t)segment << 4) + (uint32_t)offset;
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
    if (priv16_is_user()) {
        vid16_last_status = VID16_STATUS_DENIED;
        return -1;
    }
    if (mode != VID16_MODE_TEXT40 && mode != VID16_MODE_TEXT80 && mode != VID16_MODE_CGA) {
        vid16_last_status = VID16_STATUS_BADMODE;
        return -1;
    }
    vid16_state.mode = mode;
    if (mode == VID16_MODE_TEXT40) {
        vid16_state.cols = 40U;
        vid16_state.rows = 25U;
        vid16_state.segment = 0xB800U;
    } else if (mode == VID16_MODE_TEXT80) {
        vid16_state.cols = 80U;
        vid16_state.rows = 25U;
        vid16_state.segment = 0xB800U;
    } else {
        vid16_state.cols = 320U;
        vid16_state.rows = 200U;
        vid16_state.segment = 0xB800U;
    }
    vid16_state.offset = 0U;
    vid16_state.cursor_row = 0U;
    vid16_state.cursor_col = 0U;
    if (!vid16_range_ok(vid16_state.segment, vid16_state.offset, 2U)) {
        vid16_last_status = VID16_STATUS_RANGE;
        return -1;
    }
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
    cell_off = (uint16_t)(vid16_state.offset +
                           (vid16_state.cursor_row * vid16_state.cols + vid16_state.cursor_col) * 2U);
    if (!vid16_range_ok(vid16_state.segment, cell_off, 2U)) {
        vid16_last_status = VID16_STATUS_RANGE;
        return -1;
    }
    if (vid16_state.cursor_col + 1U < vid16_state.cols) {
        vid16_state.cursor_col = (uint16_t)(vid16_state.cursor_col + 1U);
    } else if (vid16_state.cursor_row + 1U < vid16_state.rows) {
        vid16_state.cursor_row = (uint16_t)(vid16_state.cursor_row + 1U);
        vid16_state.cursor_col = 0U;
    }
    (void)ch;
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
    if (vid16_set_mode(9U) == 0) {
        return -1;
    }
    return 0;
}
