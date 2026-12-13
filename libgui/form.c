#include "form.h"
#include "bridge.h"

#define FORM_HIT_NONE 0U
#define FORM_HIT_TITLE 1U
#define FORM_HIT_CLIENT 2U
#define FORM_HIT_CLOSE 3U
#define FORM_HIT_MINIMIZE 4U
#define FORM_HIT_MAXIMIZE 5U

void libgui_form_draw(const struct libgui_form *form, uint32_t client, uint32_t title, uint32_t frame) {
    uint64_t h;
    if (!form || form->w == 0ULL || form->h == 0ULL) {
        return;
    }
    if (damage_clip_active() && damage_overflow() == 0U &&
        !damage_intersects(form->x, form->y, form->w, form->h)) {
        return;
    }
    h = form->minimized ? LIBGUI_FORM_TITLE + 2ULL : form->h;
    (void)libgui_surface_fill(form->x, form->y, form->w, h, client);
    (void)libgui_surface_fill(form->x, form->y, form->w, LIBGUI_FORM_TITLE, title);
    (void)libgui_surface_fill(form->x, form->y, form->w, 1ULL, frame);
    (void)libgui_surface_fill(form->x, form->y + h - 1ULL, form->w, 1ULL, frame);
    (void)libgui_surface_fill(form->x, form->y, 1ULL, h, frame);
    (void)libgui_surface_fill(form->x + form->w - 1ULL, form->y, 1ULL, h, frame);
    if (form->w > 48ULL) {
        (void)libgui_surface_fill(form->x + form->w - 18ULL, form->y + 8ULL, 10ULL, 10ULL, 0x00F87171U);
        (void)libgui_surface_fill(form->x + form->w - 32ULL, form->y + 8ULL, 10ULL, 10ULL, 0x00FACC15U);
        (void)libgui_surface_fill(form->x + form->w - 46ULL, form->y + 8ULL, 10ULL, 10ULL, 0x004ADE80U);
    }
}

void libgui_form_client(const struct libgui_form *form, uint64_t *x, uint64_t *y, uint64_t *w, uint64_t *h) {
    if (!form) {
        return;
    }
    if (x) {
        *x = form->x + 1ULL + LIBGUI_FORM_PAD;
    }
    if (y) {
        *y = form->y + LIBGUI_FORM_TITLE + LIBGUI_FORM_PAD;
    }
    if (w) {
        *w = form->w > LIBGUI_FORM_PAD * 2ULL + 2ULL ? form->w - LIBGUI_FORM_PAD * 2ULL - 2ULL : 1ULL;
    }
    if (h) {
        *h = form->h > LIBGUI_FORM_TITLE + LIBGUI_FORM_PAD * 2ULL + 2ULL
                 ? form->h - LIBGUI_FORM_TITLE - LIBGUI_FORM_PAD * 2ULL - 2ULL
                 : 1ULL;
    }
}

uint32_t libgui_form_chrome_hit(const struct libgui_form *form, uint64_t x, uint64_t y) {
    if (!form || x < form->x || y < form->y || x >= form->x + form->w) {
        return FORM_HIT_NONE;
    }
    if (y >= form->y + LIBGUI_FORM_TITLE) {
        return FORM_HIT_CLIENT;
    }
    if (form->w > 18ULL && x >= form->x + form->w - 18ULL) {
        return FORM_HIT_CLOSE;
    }
    if (form->w > 32ULL && x >= form->x + form->w - 32ULL) {
        return FORM_HIT_MAXIMIZE;
    }
    if (form->w > 46ULL && x >= form->x + form->w - 46ULL) {
        return FORM_HIT_MINIMIZE;
    }
    return FORM_HIT_TITLE;
}
