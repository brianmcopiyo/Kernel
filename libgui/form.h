#ifndef LIBGUI_FORM_H
#define LIBGUI_FORM_H

#include <stdint.h>

#define LIBGUI_FORM_TITLE 26ULL
#define LIBGUI_FORM_PAD 12ULL

struct libgui_form {
    uint64_t x;
    uint64_t y;
    uint64_t w;
    uint64_t h;
    uint32_t focused;
    uint32_t minimized;
};

void libgui_form_draw(const struct libgui_form *form, uint32_t client, uint32_t title, uint32_t frame);
void libgui_form_client(const struct libgui_form *form, uint64_t *x, uint64_t *y, uint64_t *w, uint64_t *h);
uint32_t libgui_form_chrome_hit(const struct libgui_form *form, uint64_t x, uint64_t y);

#endif
