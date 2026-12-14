#include "palette.h"

static uint32_t g_dock_bg = 0x111827U;
static uint32_t g_dock_border = 0x334155U;
static uint32_t g_dock_active = 0xd97706U;
static uint32_t g_dock_inactive = 0x1e293bU;
static uint32_t g_dock_text = 0xf8fafcU;
static int g_dock_ready;

void libgui_palette_store_dock(uint32_t bg, uint32_t border, uint32_t active, uint32_t inactive, uint32_t text) {
    g_dock_bg = bg;
    g_dock_border = border;
    g_dock_active = active;
    g_dock_inactive = inactive;
    g_dock_text = text;
    g_dock_ready = 1;
}

int libgui_palette_dock_ready(void) {
    return g_dock_ready;
}

void libgui_palette_dock_colors(uint32_t *bg, uint32_t *border, uint32_t *active, uint32_t *inactive, uint32_t *text) {
    if (bg != 0) {
        *bg = g_dock_bg;
    }
    if (border != 0) {
        *border = g_dock_border;
    }
    if (active != 0) {
        *active = g_dock_active;
    }
    if (inactive != 0) {
        *inactive = g_dock_inactive;
    }
    if (text != 0) {
        *text = g_dock_text;
    }
}
