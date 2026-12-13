#ifndef CORE_GUI_CURSOR_H
#define CORE_GUI_CURSOR_H

#include "../gui.h"

#define GUI_CURSOR_W 8ULL
#define GUI_CURSOR_H 8ULL
#define GUI_CURSOR_CELLS 64U

void gui_cursor_reset(void);
void gui_cursor_restore_under(void);
void gui_cursor_draw_overlay(void);

#endif
