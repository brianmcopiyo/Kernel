#ifndef DRIVERS_GPU_FONT_H
#define DRIVERS_GPU_FONT_H

#include <stdint.h>

#define FONT_GLYPH_WIDTH 8U
#define FONT_GLYPH_HEIGHT 8U

extern const uint8_t font8x8_basic[128][8];

void __attribute__((no_caller_saved_registers)) font_draw_glyph(uint64_t x, uint64_t y, char c, uint32_t fg_color, uint32_t bg_color);

#endif
