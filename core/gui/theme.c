#include "theme.h"
#include "surface.h"
#include "desktop_internal.h"
#include "cursor.h"
#include "../../drivers/console/console.h"
#include "../../libgui/desktop.h"
#include "../../libgui/taskbar.h"
#include "../../libgui/palette.h"

static uint32_t theme_id;
static struct gui_palette palette;
static ui_palette_bundle_t g_bundle;
static libgui_taskbar_t g_theme_bar_colors;

static ui_palette_bundle_t palette_for_theme_id(uint32_t theme) {
    ui_palette_bundle_t out;
    if (theme == GUI_THEME_LIGHT) {
        out.desktop_bg = 0x00E8ECF2U;
        out.grid_line = 0x00D5DDE8U;
        out.top_bar_bg = 0x00DCE3EDU;
        out.dock_bg = 0x00DCE3EDU;
        out.pill_active = 0x002563EBU;
        out.pill_inactive = 0x00CBD5E1U;
        out.text_fg = 0x000F172AU;
        out.term_bg = 0x00F8FAFCU;
        out.term_fg = 0x000F172AU;
        out.cursor_accent = 0x001D4ED8U;
        return out;
    }
    if (theme == GUI_THEME_HIGH) {
        out.desktop_bg = 0x001E1B18U;
        out.grid_line = 0x00332C25U;
        out.top_bar_bg = 0x0029231EU;
        out.dock_bg = 0x0029231EU;
        out.pill_active = 0x00E09F3EU;
        out.pill_inactive = 0x003D342BU;
        out.text_fg = 0x00FAF3E0U;
        out.term_bg = 0x00161310U;
        out.term_fg = 0x00FAF3E0U;
        out.cursor_accent = 0x00F59E0BU;
        return out;
    }
    out.desktop_bg = 0x000F172AU;
    out.grid_line = 0x001A253AU;
    out.top_bar_bg = 0x00111827U;
    out.dock_bg = 0x00111827U;
    out.pill_active = 0x00F59E0BU;
    out.pill_inactive = 0x001E293BU;
    out.text_fg = 0x00F8FAFCU;
    out.term_bg = 0x000B1120U;
    out.term_fg = 0x00E2E8F0U;
    out.cursor_accent = 0x00FBBF24U;
    return out;
}

static void bundle_to_gui_palette(const ui_palette_bundle_t *b) {
    if (!b) {
        return;
    }
    palette.frame = b->grid_line;
    palette.title = b->top_bar_bg;
    palette.client = b->desktop_bg;
    palette.accent = b->pill_active;
    palette.status = b->dock_bg;
    palette.meter = b->pill_active;
    palette.text = b->text_fg;
    palette.button = b->pill_inactive;
    palette.hover = b->grid_line;
    palette.active = b->pill_active;
}

void apply_theme_bundle_all_layers(uint32_t theme) {
    if (theme > GUI_THEME_HIGH) {
        theme = GUI_THEME_DARK;
    }
    theme_id = theme;
    g_bundle = palette_for_theme_id(theme);
    bundle_to_gui_palette(&g_bundle);
    cursor_set_accent_color(g_bundle.cursor_accent);
    console_set_palette(g_bundle.term_fg, g_bundle.term_bg);
    libgui_desktop_set_palette(&desktop_layer, g_bundle.desktop_bg, g_bundle.grid_line, g_bundle.cursor_accent);
    libgui_palette_store_dock(g_bundle.dock_bg, g_bundle.grid_line, g_bundle.pill_active, g_bundle.pill_inactive,
                              g_bundle.text_fg);
    libgui_taskbar_set_palette(&g_theme_bar_colors, g_bundle.dock_bg, g_bundle.grid_line, g_bundle.pill_active,
                               g_bundle.pill_inactive, g_bundle.text_fg);
    surface_mark_full_dirty();
}

void gui_theme_reset(void) {
    (void)gui_set_theme(GUI_THEME_DARK);
}

int gui_set_theme(uint32_t theme) {
    if (theme > GUI_THEME_HIGH) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    apply_theme_bundle_all_layers(theme);
    gui_set_status(GUI_STATUS_OK);
    return 0;
}

uint32_t gui_theme(void) {
    return theme_id;
}

const struct gui_palette *gui_palette(void) {
    return &palette;
}

const ui_palette_bundle_t *gui_theme_bundle(void) {
    return &g_bundle;
}
