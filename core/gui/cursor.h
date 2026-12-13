#ifndef CORE_GUI_CURSOR_H
#define CORE_GUI_CURSOR_H

#include "../gui.h"

#define GUI_CURSOR_W 8ULL
#define GUI_CURSOR_H 8ULL
#define GUI_CURSOR_CELLS 64U

void gui_cursor_reset(void);
void gui_cursor_restore_under(void);
void gui_cursor_draw_overlay(void);
void cursor_begin_paint(int32_t fb_w, int32_t fb_h);
void cursor_end_paint(int32_t x, int32_t y, int32_t fb_w, int32_t fb_h, uint32_t accent);

#endif
