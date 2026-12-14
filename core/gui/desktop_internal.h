#ifndef CORE_GUI_DESKTOP_INTERNAL_H
#define CORE_GUI_DESKTOP_INTERNAL_H

#include "desktop.h"
#include "surface.h"
#include "widget.h"
#include "theme.h"
#include "cursor.h"
#include "../gui.h"
#include "../gpu.h"
#include "../sched.h"
#include "../job.h"
#include "../smp.h"
#include "../textmetric.h"
#include "../../arch/x86_64/pit.h"
#include "../../arch/variant.h"
#include "../../drivers/gpu/framebuffer.h"
#include "../../drivers/gpu/font.h"
#include "../../drivers/console/console.h"
#include "../../drivers/bus/rtc.h"
#include "../../mm/pmm.h"
#include "../../libgui/libgui.h"

#define DESKTOP_BAR_H 28ULL
#define DESKTOP_DOCK_H 36ULL
#define DESKTOP_PAD 12ULL
#define DESKTOP_TERM_ID 0U
#define DESKTOP_SYS_ID 1U
#define DESKTOP_ABOUT_ID 2U
#define DESKTOP_DOCK_ITEM_TERM 0
#define DESKTOP_DOCK_ITEM_SYSMON 1
#define DESKTOP_DOCK_ITEM_ABOUT 2
#define DESKTOP_DOCK_ITEM_THEME 3
#define DESKTOP_DOCK_ITEM_COUNT 4

extern int desktop_on;
extern uint32_t term_id;
extern uint32_t sys_id;
extern uint32_t about_id;
extern uint32_t drag_id;
extern uint32_t dragging;
extern uint32_t resize_id;
extern uint32_t resizing;
extern int32_t drag_mx;
extern int32_t drag_my;
extern int32_t resize_mx;
extern int32_t resize_my;
extern uint8_t last_buttons;
extern uint64_t last_tick_paint;
extern libgui_desktop_t desktop_layer;

uint32_t rgb(uint8_t r, uint8_t g, uint8_t b);
uint32_t col_desktop(void);
uint32_t col_panel(void);
uint32_t col_term(void);
uint32_t col_text(void);
uint32_t col_muted(void);
uint32_t col_line(void);
uint32_t col_accent(void);
void draw_str(uint64_t x, uint64_t y, const char *text, uint32_t fg, uint32_t bg);
void draw_u64(uint64_t x, uint64_t y, uint64_t value, uint32_t fg, uint32_t bg);
void draw_hex64(uint64_t x, uint64_t y, uint64_t value, uint32_t fg, uint32_t bg);
const char *theme_name(void);
void paint_wallpaper(uint64_t sw, uint64_t sh);
void paint_wallpaper_damage(uint64_t sw, uint64_t sh);
void paint_damage_span(int32_t dx, int32_t dy, int32_t dw, int32_t dh);
void paint_damage_span_ex(int32_t dx, int32_t dy, int32_t dw, int32_t dh, int32_t force_full);
void paint_span_unoccluded(int32_t win_id, int32_t rx, int32_t ry, int32_t rw, int32_t rh, int32_t dx, int32_t dy,
                           int32_t dw, int32_t dh, uint32_t color);
int box_intersects_top_occluder(int32_t win_id, int32_t x0, int32_t y0, int32_t x1, int32_t y1);
int point_occluded_by_higher_window(int32_t win_id, int32_t px, int32_t py);
void sync_terminal_viewport_preserve_text(void);
void drag_begin(int32_t win_id, int32_t px, int32_t py);
void drag_update(int32_t px, int32_t py, int32_t min_y, int32_t max_w, int32_t max_h);
void drag_end(void);
void cancel_window_manipulation_if_active(int32_t revert_geometry);
void input_commit_or_abort_on_slot_change(int32_t changed_win_id);
void input_release_active_action(int32_t px, int32_t py);
void gui_desktop_tick_scoped(uint64_t now_tick);
void gui_desktop_tick_overlap_safe(uint64_t now_tick);
uint32_t current_cursor_accent(void);
void paint_top_bar(uint64_t sw);
void paint_window_chrome(uint32_t id, const char *title, uint32_t client);
void paint_sysmon(uint64_t sw, uint64_t sh);
void paint_about(void);
void paint_dock(uint64_t sw, uint64_t sh);
void desktop_dock_prepare(libgui_taskbar_t *bar, int32_t sw, int32_t sh);
void desktop_mark_dock_dirty(void);
int32_t active_focused_dock_slot(void);
void desktop_pointer_mark_dirty(int32_t old_x, int32_t old_y, int32_t new_x, int32_t new_y);
void bind_terminal(void);
void layout_windows(uint64_t sw, uint64_t sh);
void desktop_glyph_before(void);
void desktop_glyph_after(void);
void desktop_console_damage(uint64_t x, uint64_t y, uint64_t w, uint64_t h);
int desktop_window_intersects(uint32_t id);
void gui_desktop_present_damage(void);
void gui_desktop_flush_frame_clean(libgui_frame_pace_t *pace);
void gui_desktop_flush_frame(libgui_frame_pace_t *pace);
void gui_desktop_present_budgeted(libgui_frame_pace_t *pace);
void gui_desktop_frame_step(uint64_t now_tick, uint64_t pit_hz);

#endif
