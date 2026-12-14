#ifndef CORE_GUI_APPS_TERMINAL_H
#define CORE_GUI_APPS_TERMINAL_H

#include <stdint.h>
#include "../paint.h"
#include "../widget.h"
#include "client.h"

extern uint64_t term_cx;
extern uint64_t term_cy;
extern uint64_t term_cw;
extern uint64_t term_ch;
extern int term_bound;

void terminal_sync_viewport(void);
void terminal_bind_paint(void);
void terminal_paint_chrome(void);
void terminal_paint_client_front(struct gui_window *w, const ui_z_node_t *order, int32_t idx, ui_rect_t clip);
void terminal_report_console_damage(uint64_t x, uint64_t y, uint64_t w, uint64_t h);
void terminal_report_row_damage(uint32_t row);
int terminal_fill_viewport(app_client_viewport_t *out);

#endif
