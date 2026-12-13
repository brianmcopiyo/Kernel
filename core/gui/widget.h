#ifndef CORE_GUI_WIDGET_H
#define CORE_GUI_WIDGET_H

#include "../gui.h"
#include "../../libgui/form.h"

#define GUI_WINDOW_MAX 8U
#define GUI_CHROME_PX 12ULL
#define GUI_RESIZE_PX 8ULL

void widget_reset(void);
int widget_paint_all(void);
int widget_raise(uint32_t id);
int widget_lower(uint32_t id);
int widget_cycle_focus(void);
uint32_t widget_hit_test(uint64_t x, uint64_t y, uint32_t *out_id);
int widget_window_move(uint32_t id, uint64_t x, uint64_t y);
int widget_window_resize(uint32_t id, uint64_t w, uint64_t h);
int widget_window_minimize(uint32_t id);
int widget_window_toggle_max(uint32_t id);
int widget_window_close(uint32_t id);
int widget_fill_form(uint32_t id, struct libgui_form *form);

#endif
