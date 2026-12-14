#ifndef LIBGUI_PALETTE_H
#define LIBGUI_PALETTE_H

#include <stdint.h>

typedef struct {
    uint32_t desktop_bg;
    uint32_t desktop_grid;
    uint32_t desktop_accent;
    uint32_t dock_bg;
    uint32_t dock_border;
    uint32_t pill_active;
    uint32_t pill_inactive;
    uint32_t pill_text;
} libgui_palette_t;

void libgui_palette_store_dock(uint32_t bg, uint32_t border, uint32_t active, uint32_t inactive, uint32_t text);
int libgui_palette_dock_ready(void);
void libgui_palette_dock_colors(uint32_t *bg, uint32_t *border, uint32_t *active, uint32_t *inactive, uint32_t *text);

#endif
