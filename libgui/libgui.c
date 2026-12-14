#include "libgui.h"
#include "../core/gui/surface.h"

void libgui_init(void) {
    libgui_bridge_init();
    libgui_pointer_reset();
    damage_clear();
}
