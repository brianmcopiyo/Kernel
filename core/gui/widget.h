#ifndef CORE_GUI_WIDGET_H
#define CORE_GUI_WIDGET_H

#include "../gui.h"
#include "../../libgui/form.h"

#define GUI_WINDOW_MAX 8U
#define GUI_CHROME_PX 12ULL
#define GUI_RESIZE_PX 8ULL

struct gui_window;

void widget_reset(void);
int widget_paint_all(void);
int widget_raise(uint32_t id);
void window_focus_and_raise_clean(int32_t target_id);
int32_t pick_next_focusable_window(int32_t exclude_id);
void window_close_slot(int32_t win_id);
void close_window_and_refocus(int32_t win_id);
void mark_window_with_border_dirty(const struct gui_window *w);
void mark_overlapping_windows_dirty(int32_t target_id);
void mark_overlapping_intersection_dirty(int32_t target_id);
void desktop_mark_dock_dirty(void);
int widget_lower(uint32_t id);
int widget_cycle_focus(void);
uint32_t widget_hit_test(uint64_t x, uint64_t y, uint32_t *out_id);
int widget_window_move(uint32_t id, uint64_t x, uint64_t y);
int widget_window_resize(uint32_t id, uint64_t w, uint64_t h);
int widget_window_minimize(uint32_t id);
int widget_window_toggle_max(uint32_t id);
int widget_window_close(uint32_t id);
int widget_fill_form(uint32_t id, libgui_form_t *form);
struct gui_window *window_slot_active(int32_t id);
int32_t window_current_height(const struct gui_window *win);
int32_t topmost_window_hit_test(int32_t px, int32_t py, int32_t *out_region);
void window_drag_step_locked(int32_t win_id, int32_t new_x, int32_t new_y, int32_t min_y, int32_t max_w, int32_t max_h);
void emit_drag_delta_damage(int32_t old_x, int32_t old_y, int32_t new_x, int32_t new_y, int32_t w, int32_t h);
void drag_move_window_clean(int32_t win_id, int32_t target_x, int32_t target_y, int32_t min_y, int32_t max_w,
                            int32_t max_h);

#endif
