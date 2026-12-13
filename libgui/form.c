#include "form.h"
#include "bridge.h"

uint64_t libgui_form_height(const struct libgui_form *form) {
    if (!form) {
        return 0ULL;
    }
    if (form->minimized) {
        return LIBGUI_FORM_TITLE + 2ULL;
    }
    return form->h;
}

void libgui_form_draw(const struct libgui_form *form, uint32_t client, uint32_t title, uint32_t frame) {
    uint64_t h;
    uint64_t bx;
    if (!form || form->w == 0ULL || form->h == 0ULL) {
        return;
    }
    h = libgui_form_height(form);
    if (damage_clip_active() && damage_overflow() == 0U && !damage_intersects(form->x, form->y, form->w, h)) {
        return;
    }
    (void)libgui_surface_fill(form->x, form->y, form->w, h, client);
    (void)libgui_surface_fill(form->x, form->y, form->w, LIBGUI_FORM_TITLE, title);
    (void)libgui_surface_fill(form->x, form->y, form->w, 1ULL, frame);
    (void)libgui_surface_fill(form->x, form->y + h - 1ULL, form->w, 1ULL, frame);
    (void)libgui_surface_fill(form->x, form->y, 1ULL, h, frame);
    (void)libgui_surface_fill(form->x + form->w - 1ULL, form->y, 1ULL, h, frame);
    if (form->w > 48ULL) {
        bx = form->x + form->w - 8ULL - LIBGUI_FORM_BTN;
        (void)libgui_surface_fill(bx, form->y + 8ULL, LIBGUI_FORM_BTN, LIBGUI_FORM_BTN, 0x00F87171U);
        bx = bx - LIBGUI_FORM_BTN - LIBGUI_FORM_BTN_GAP;
        (void)libgui_surface_fill(bx, form->y + 8ULL, LIBGUI_FORM_BTN, LIBGUI_FORM_BTN, 0x00FACC15U);
        bx = bx - LIBGUI_FORM_BTN - LIBGUI_FORM_BTN_GAP;
        (void)libgui_surface_fill(bx, form->y + 8ULL, LIBGUI_FORM_BTN, LIBGUI_FORM_BTN, 0x004ADE80U);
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
    uint64_t h;
    uint64_t close_x;
    uint64_t max_x;
    uint64_t min_x;
    if (!form || form->w == 0ULL) {
        return LIBGUI_FORM_HIT_NONE;
    }
    h = libgui_form_height(form);
    if (x < form->x || y < form->y || x >= form->x + form->w || y >= form->y + h) {
        return LIBGUI_FORM_HIT_NONE;
    }
    if (form->minimized == 0U && h > LIBGUI_FORM_RESIZE && form->w > LIBGUI_FORM_RESIZE &&
        y >= form->y + h - LIBGUI_FORM_RESIZE && x >= form->x + form->w - LIBGUI_FORM_RESIZE) {
        return LIBGUI_FORM_HIT_RESIZE;
    }
    if (y >= form->y + LIBGUI_FORM_TITLE) {
        return form->minimized ? LIBGUI_FORM_HIT_TITLE : LIBGUI_FORM_HIT_CLIENT;
    }
    close_x = form->w > 18ULL ? form->x + form->w - 18ULL : form->x;
    max_x = form->w > 32ULL ? form->x + form->w - 32ULL : form->x;
    min_x = form->w > 46ULL ? form->x + form->w - 46ULL : form->x;
    if (form->w > 18ULL && x >= close_x) {
        return LIBGUI_FORM_HIT_CLOSE;
    }
    if (form->w > 32ULL && x >= max_x) {
        return LIBGUI_FORM_HIT_MAXIMIZE;
    }
    if (form->w > 46ULL && x >= min_x) {
        return LIBGUI_FORM_HIT_MINIMIZE;
    }
    return LIBGUI_FORM_HIT_TITLE;
}
