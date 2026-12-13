#ifndef LIBGUI_FORM_H
#define LIBGUI_FORM_H

#include <stdint.h>

enum {
    LIBGUI_FORM_HIT_NONE = 0,
    LIBGUI_FORM_HIT_CLIENT = 1,
    LIBGUI_FORM_HIT_TITLE = 2,
    LIBGUI_FORM_HIT_CLOSE = 3,
    LIBGUI_FORM_HIT_MAX = 4,
    LIBGUI_FORM_HIT_MIN = 5,
    LIBGUI_FORM_HIT_RESIZE = 6
};

#define LIBGUI_FORM_HIT_MAXIMIZE LIBGUI_FORM_HIT_MAX
#define LIBGUI_FORM_HIT_MINIMIZE LIBGUI_FORM_HIT_MIN

typedef struct {
    int32_t x;
    int32_t y;
    int32_t w;
    int32_t h;
    int32_t title_h;
    int32_t border_px;
    int32_t resize_px;
    int32_t focused;
    int32_t minimized;
    int32_t maximized;
    uint32_t title_color;
    uint32_t border_color;
    uint32_t client_color;
    uint32_t close_color;
    uint32_t max_color;
    uint32_t min_color;
} libgui_form_t;

void libgui_form_init(libgui_form_t *form, int32_t x, int32_t y, int32_t w, int32_t h, int32_t title_h);
void libgui_form_set_occlude_win(int32_t win_id);
void libgui_form_paint_damaged(const libgui_form_t *form, int32_t dx, int32_t dy, int32_t dw, int32_t dh);
int libgui_form_hit(const libgui_form_t *form, int32_t px, int32_t py);
void libgui_form_client_rect(const libgui_form_t *form, int32_t *out_x, int32_t *out_y, int32_t *out_w, int32_t *out_h);

#endif
