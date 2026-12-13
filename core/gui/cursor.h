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
void cursor_restore_before_draw(int32_t fb_w, int32_t fb_h);
void cursor_save_and_draw(int32_t px, int32_t py, int32_t fb_w, int32_t fb_h, uint32_t color);
void cursor_ensure_visible(void);
void cursor_set_accent_color(uint32_t color);
uint32_t cursor_accent_color(void);
void pointer_overlay_hide_before_paint(int32_t fb_w, int32_t fb_h);
void pointer_overlay_show_after_paint(int32_t x, int32_t y, int32_t fb_w, int32_t fb_h, uint32_t fg);
int pointer_overlay_saved(void);

#endif
