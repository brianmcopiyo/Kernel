#ifndef CORE_GUI_THEME_H
#define CORE_GUI_THEME_H

#include "../gui.h"

typedef struct {
    uint32_t desktop_bg;
    uint32_t grid_line;
    uint32_t top_bar_bg;
    uint32_t dock_bg;
    uint32_t pill_active;
    uint32_t pill_inactive;
    uint32_t text_fg;
    uint32_t term_bg;
    uint32_t term_fg;
    uint32_t cursor_accent;
} ui_palette_bundle_t;

void gui_theme_reset(void);
void apply_theme_bundle_all_layers(uint32_t theme);
const ui_palette_bundle_t *gui_theme_bundle(void);

#endif
