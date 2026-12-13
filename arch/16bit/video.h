#ifndef ARCH_16BIT_VIDEO_H
#define ARCH_16BIT_VIDEO_H

#include <stdint.h>
#include "width.h"

#define VID16_ADDR_LIMIT 0xFFFFFU
#define VID16_PAGE_CAP 4U
#define VID16_MODE_TEXT40 0U
#define VID16_MODE_TEXT80 1U
#define VID16_MODE_CGA 2U

#define VID16_STATUS_OK 0U
#define VID16_STATUS_DENIED 1U
#define VID16_STATUS_RANGE 2U
#define VID16_STATUS_BADMODE 3U

struct vid16_desc {
    uint16_t segment;
    uint16_t offset;
    uint16_t rows;
    uint16_t cols;
    uint16_t mode;
    uint16_t attribute;
    uint16_t page;
    uint16_t cursor_row;
    uint16_t cursor_col;
};

void vid16_init(void);
uint16_t vid16_rows(void);
uint16_t vid16_cols(void);
uint16_t vid16_mode(void);
uint16_t vid16_page(void);
uint16_t vid16_cursor_row(void);
uint16_t vid16_cursor_col(void);
uint16_t vid16_attribute(void);
uint16_t vid16_status(void);
int vid16_range_ok(uint16_t segment, uint16_t offset, uint16_t bytes);
int vid16_set_mode(uint16_t mode);
int vid16_set_page(uint16_t page);
int vid16_set_cursor(uint16_t row, uint16_t col);
int vid16_set_attribute(uint16_t attr);
int vid16_write_char(uint16_t ch);
const struct vid16_desc *vid16_get(void);
int mode16_set(uint16_t mode);
uint16_t mode16_get(void);
int vid16_self_test(void);

#endif
