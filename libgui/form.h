#ifndef LIBGUI_FORM_H
#define LIBGUI_FORM_H

#include <stdint.h>

#define LIBGUI_FORM_TITLE 26ULL
#define LIBGUI_FORM_PAD 12ULL
#define LIBGUI_FORM_BTN 10ULL
#define LIBGUI_FORM_BTN_GAP 4ULL
#define LIBGUI_FORM_RESIZE 8ULL

#define LIBGUI_FORM_HIT_NONE 0U
#define LIBGUI_FORM_HIT_TITLE 1U
#define LIBGUI_FORM_HIT_CLIENT 2U
#define LIBGUI_FORM_HIT_CLOSE 3U
#define LIBGUI_FORM_HIT_MINIMIZE 4U
#define LIBGUI_FORM_HIT_MAXIMIZE 5U
#define LIBGUI_FORM_HIT_RESIZE 6U

struct libgui_form {
    uint64_t x;
    uint64_t y;
    uint64_t w;
    uint64_t h;
    uint32_t focused;
    uint32_t minimized;
    uint32_t maximized;
};

void libgui_form_draw(const struct libgui_form *form, uint32_t client, uint32_t title, uint32_t frame);
void libgui_form_client(const struct libgui_form *form, uint64_t *x, uint64_t *y, uint64_t *w, uint64_t *h);
uint64_t libgui_form_height(const struct libgui_form *form);
uint32_t libgui_form_chrome_hit(const struct libgui_form *form, uint64_t x, uint64_t y);

#endif
