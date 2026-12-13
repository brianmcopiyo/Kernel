#ifndef CORE_TEXTMETRIC_H
#define CORE_TEXTMETRIC_H

#include <stdint.h>

#define TEXTMETRIC_STATUS_OK 0U
#define TEXTMETRIC_STATUS_RANGE 1U
#define TEXTMETRIC_GAP_DEFAULT 1ULL
#define TEXTMETRIC_WORD_DEFAULT 6ULL
#define TEXTMETRIC_LEAD_DEFAULT 12ULL
#define TEXTMETRIC_MARGIN_DEFAULT 20ULL

struct textmetric_state {
    uint64_t glyph_w;
    uint64_t glyph_h;
    uint64_t char_gap;
    uint64_t word_gap;
    uint64_t line_leading;
    uint64_t char_adv;
    uint64_t margin_left;
    uint64_t margin_top;
    uint64_t margin_right;
    uint64_t margin_bottom;
    uint64_t wrap_width;
    uint64_t wrap_height;
    uint64_t pitch;
    uint64_t bpp;
    uint32_t status;
};

void textmetric_init(void);
void textmetric_refresh(void);
uint64_t textmetric_glyph_w(void);
uint64_t textmetric_glyph_h(void);
uint64_t textmetric_char_gap(void);
uint64_t textmetric_word_gap(void);
uint64_t textmetric_line_leading(void);
uint64_t textmetric_char_adv(void);
uint64_t textmetric_margin_left(void);
uint64_t textmetric_margin_top(void);
uint64_t textmetric_margin_right(void);
uint64_t textmetric_margin_bottom(void);
uint64_t textmetric_wrap_width(void);
uint64_t textmetric_wrap_height(void);
uint64_t textmetric_pitch(void);
uint64_t textmetric_bpp(void);
uint64_t textmetric_pixel_offset(uint64_t x, uint64_t y);
uint64_t textmetric_cell_x(uint64_t col);
uint64_t textmetric_cell_y(uint64_t row);
uint32_t textmetric_status(void);
int textmetric_set_glyph(uint64_t width, uint64_t height);
int textmetric_set_spacing(uint64_t char_gap, uint64_t word_gap, uint64_t line_leading);
int textmetric_set_margins(uint64_t left, uint64_t top, uint64_t right, uint64_t bottom);
int textmetric_set_wrap(uint64_t width, uint64_t height);
const struct textmetric_state *textmetric_get(void);
int textmetric_self_test(void);

#endif
