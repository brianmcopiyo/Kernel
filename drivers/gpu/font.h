#ifndef DRIVERS_GPU_FONT_H
#define DRIVERS_GPU_FONT_H

#include <stdint.h>

#define FONT_GLYPH_WIDTH 8U
#define FONT_GLYPH_HEIGHT 8U
#define FONT_CHAR_GAP_DEFAULT 2ULL
#define FONT_WORD_GAP_DEFAULT 8ULL
#define FONT_LINE_LEADING_DEFAULT 14ULL
#define FONT_MARGIN_X_DEFAULT 24ULL
#define FONT_MARGIN_Y_DEFAULT 24ULL

extern const uint8_t font8x8_basic[128][8];

void font_layout_init(void);
uint64_t font_glyph_width(void);
uint64_t font_glyph_height(void);
uint64_t font_char_gap(void);
uint64_t font_word_gap(void);
uint64_t font_line_leading(void);
uint64_t font_char_advance(void);
uint64_t font_margin_x(void);
uint64_t font_margin_y(void);
uint64_t font_margin_right(void);
uint64_t font_margin_bottom(void);
uint64_t font_cell_x(uint64_t col);
uint64_t font_cell_y(uint64_t row);
uint64_t font_scanline_offset(uint64_t x, uint64_t y, uint64_t pitch, uint64_t bpp);
int font_set_glyph_size(uint64_t width, uint64_t height);
int font_set_spacing(uint64_t char_gap, uint64_t word_gap, uint64_t line_leading);
int font_set_margins(uint64_t left, uint64_t top, uint64_t right, uint64_t bottom);
void __attribute__((no_caller_saved_registers)) font_draw_glyph(uint64_t x, uint64_t y, char c, uint32_t fg_color, uint32_t bg_color);

#endif
