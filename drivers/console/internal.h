#ifndef DRIVERS_CONSOLE_INTERNAL_H
#define DRIVERS_CONSOLE_INTERNAL_H

#include "console.h"
#include "../gpu/font.h"
#include "../gpu/framebuffer.h"
#include "../serial/uart16550.h"
#include <stddef.h>

enum console_ansi_state {
    ANSI_NONE = 0,
    ANSI_ESC = 1,
    ANSI_CSI = 2
};

#define CONSOLE_KEEP_ROWS 64U
#define CONSOLE_KEEP_COLS 128U

extern uint64_t cursor_col;
extern uint64_t cursor_row;
extern uint64_t max_cols;
extern uint64_t max_rows;
extern uint32_t fg_color;
extern uint32_t default_fg_color;
extern uint32_t bg_color;
extern int fb_active;
extern int fb_output_enabled;
extern int view_bound;
extern uint64_t view_x;
extern uint64_t view_y;
extern uint64_t view_w;
extern uint64_t view_h;
extern void (*char_sink)(char c);
extern void (*glyph_before)(void);
extern void (*glyph_after)(void);
extern void (*damage_hook)(uint64_t x, uint64_t y, uint64_t w, uint64_t h);
extern char keep_buf[CONSOLE_KEEP_ROWS][CONSOLE_KEEP_COLS];
extern uint64_t keep_used;
extern uint64_t keep_col;
extern uint64_t keep_row;
extern enum console_ansi_state ansi_state;
extern char ansi_buf[32];
extern size_t ansi_len;
extern int (*glyph_occlude)(int32_t win_id, int32_t x0, int32_t y0, int32_t x1, int32_t y1);

void __attribute__((no_caller_saved_registers)) console_keep_clear(void);
void __attribute__((no_caller_saved_registers)) console_keep_store(uint64_t col, uint64_t row, char ch);
void __attribute__((no_caller_saved_registers)) console_keep_scroll(void);
void console_recompute_grid(const struct framebuffer_info *fb);
void __attribute__((no_caller_saved_registers)) console_scroll_viewport_guarded(void);
void __attribute__((no_caller_saved_registers)) console_newline(void);
void __attribute__((no_caller_saved_registers)) console_color_from_256(unsigned int idx, uint8_t *red, uint8_t *green, uint8_t *blue);
void __attribute__((no_caller_saved_registers)) console_apply_sgr(const char *seq, size_t len);
void __attribute__((no_caller_saved_registers)) console_mark_cell(uint64_t col, uint64_t row);
void __attribute__((no_caller_saved_registers)) console_clamp_cursor(void);
int __attribute__((no_caller_saved_registers)) console_cell_in_viewport(uint64_t col, uint64_t row);
int32_t __attribute__((no_caller_saved_registers)) clip_i32_min(int32_t a, int32_t b);
int32_t __attribute__((no_caller_saved_registers)) clip_i32_max(int32_t a, int32_t b);
int __attribute__((no_caller_saved_registers)) glyph_pixel_occluded(int32_t px, int32_t py);
int __attribute__((no_caller_saved_registers)) glyph_cell_occluded(int32_t x0, int32_t y0, int32_t x1, int32_t y1);
void __attribute__((no_caller_saved_registers)) console_put_pixel_guarded(int32_t px, int32_t py, uint32_t color, int32_t vx, int32_t vy, int32_t vw, int32_t vh);
uint8_t __attribute__((no_caller_saved_registers)) console_buf_cell_or_space(int32_t col, int32_t row);
void __attribute__((no_caller_saved_registers)) console_draw_cell_in_viewport(int32_t cell_col, int32_t cell_row, uint8_t ch, uint32_t fg, uint32_t bg,
                                   int32_t clip_x, int32_t clip_y, int32_t clip_w, int32_t clip_h);
void __attribute__((no_caller_saved_registers)) console_draw_text_cursor(int32_t cur_col, int32_t cur_row, uint32_t cur_color, int32_t clip_x, int32_t clip_y,
                              int32_t clip_w, int32_t clip_h);
void __attribute__((no_caller_saved_registers)) console_draw_char(char c);

#endif
