#ifndef CORE_GUI_APPS_CLIENT_H
#define CORE_GUI_APPS_CLIENT_H

#include <stdint.h>

typedef struct app_client_viewport {
    int32_t x;
    int32_t y;
    int32_t w;
    int32_t h;
} app_client_viewport_t;

typedef struct app_client_damage {
    int32_t x;
    int32_t y;
    int32_t w;
    int32_t h;
} app_client_damage_t;

typedef struct app_client_paint {
    int32_t front_limit;
    int32_t clip_x;
    int32_t clip_y;
    int32_t clip_w;
    int32_t clip_h;
    int clip_active;
} app_client_paint_t;

#endif
