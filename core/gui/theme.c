#include "theme.h"
#include "surface.h"

static uint32_t theme_id;
static struct gui_palette palette;

void gui_theme_reset(void) {
    (void)gui_set_theme(GUI_THEME_DARK);
}

int gui_set_theme(uint32_t theme) {
    if (theme > GUI_THEME_HIGH) {
        gui_set_status(GUI_STATUS_RANGE);
        return -1;
    }
    theme_id = theme;
    if (theme == GUI_THEME_LIGHT) {
        palette.frame = 0x00B0B8C0U;
        palette.title = 0x00E6EDF3U;
        palette.client = 0x00F4F6F8U;
        palette.accent = 0x002A6FDBU;
        palette.status = 0x00D0D6DCU;
        palette.meter = 0x0026A269U;
        palette.text = 0x00141820U;
        palette.button = 0x00D8DEE4U;
        palette.hover = 0x00C4CCD4U;
        palette.active = 0x002A6FDBU;
    } else if (theme == GUI_THEME_HIGH) {
        palette.frame = 0x00FFFF00U;
        palette.title = 0x00000000U;
        palette.client = 0x00000000U;
        palette.accent = 0x00FFFFFFU;
        palette.status = 0x00000000U;
        palette.meter = 0x00FFFF00U;
        palette.text = 0x00FFFFFFU;
        palette.button = 0x00000000U;
        palette.hover = 0x00FFFF00U;
        palette.active = 0x00FFFFFFU;
    } else {
        theme_id = GUI_THEME_DARK;
        palette.frame = GUI_COLOR_FRAME;
        palette.title = GUI_COLOR_TITLE;
        palette.client = GUI_COLOR_CLIENT;
        palette.accent = GUI_COLOR_ACCENT;
        palette.status = GUI_COLOR_STATUS;
        palette.meter = GUI_COLOR_METER;
        palette.text = GUI_COLOR_TEXT;
        palette.button = GUI_COLOR_BUTTON;
        palette.hover = GUI_COLOR_HOVER;
        palette.active = GUI_COLOR_ACTIVE;
    }
    gui_set_status(GUI_STATUS_OK);
    return 0;
}

uint32_t gui_theme(void) {
    return theme_id;
}

const struct gui_palette *gui_palette(void) {
    return &palette;
}
