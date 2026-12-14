#ifndef CORE_GUI_APPS_SYSMON_H
#define CORE_GUI_APPS_SYSMON_H

#include <stdint.h>
#include "client.h"

void sysmon_paint(uint64_t sw, uint64_t sh);
void sysmon_paint_chrome(void);
void sysmon_mark_tick_dirty(void);
int sysmon_fill_client_damage(app_client_damage_t *out);

#endif
