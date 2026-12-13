#include "bridge.h"
#include "pointer.h"
#include "../drivers/gpu/framebuffer.h"
#include "../core/syscall.h"
#include "../core/gui/surface.h"

#define LIBGUI_EVENT_CAP 64U

static struct libgui_event ev_ring[LIBGUI_EVENT_CAP];
static uint32_t ev_head;
static uint32_t ev_tail;

void libgui_bridge_init(void) {
    ev_head = 0U;
    ev_tail = 0U;
}

int libgui_event_post(const struct libgui_event *event) {
    uint32_t next;
    if (!event) {
        return -1;
    }
    next = (ev_head + 1U) % LIBGUI_EVENT_CAP;
    if (next == ev_tail) {
        return -1;
    }
    ev_ring[ev_head] = *event;
    ev_head = next;
    return 0;
}

int libgui_event_poll(struct libgui_event *out) {
    if (!out || ev_tail == ev_head) {
        return 0;
    }
    *out = ev_ring[ev_tail];
    ev_tail = (ev_tail + 1U) % LIBGUI_EVENT_CAP;
    return 1;
}

int libgui_bridge_poll_event(libgui_event_t *out) {
    return libgui_event_poll(out);
}

int libgui_surface_put(uint64_t x, uint64_t y, uint32_t color) {
    if (damage_clip_active() && damage_overflow() == 0U && !damage_intersects(x, y, 1ULL, 1ULL)) {
        return 0;
    }
    framebuffer_put_pixel(x, y, color);
    return 0;
}

uint32_t libgui_surface_get(uint64_t x, uint64_t y) {
    return framebuffer_get_pixel(x, y);
}

int libgui_surface_fill(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint32_t color) {
    struct gui_rect req;
    uint32_t i;
    uint32_t n;
    req.x = x;
    req.y = y;
    req.w = w;
    req.h = h;
    if (damage_clip_active() && damage_overflow() == 0U) {
        n = compositor_dirty_count();
        if (n == 0U) {
            return 0;
        }
        for (i = 0U; i < n; i++) {
            struct gui_rect hit;
            const struct gui_rect *dirty = compositor_dirty_at(i);
            if (!dirty) {
                continue;
            }
            if (surface_intersect(req, *dirty, &hit)) {
                framebuffer_fill_rect(hit.x, hit.y, hit.w, hit.h, color);
            }
        }
        return 0;
    }
    framebuffer_fill_rect(x, y, w, h, color);
    return 0;
}

int libgui_surface_size(uint64_t *width, uint64_t *height) {
    struct framebuffer_info fb = framebuffer_get_info();
    if (!fb.ready) {
        return -1;
    }
    if (width) {
        *width = fb.width;
    }
    if (height) {
        *height = fb.height;
    }
    return 0;
}

uint64_t libgui_bridge_syscall_event(uint64_t kind, uint64_t arg0, uint64_t arg1, uint64_t arg2) {
    struct libgui_event ev;
    ev.type = (uint32_t)kind;
    ev.x = (int32_t)arg0;
    ev.y = (int32_t)arg1;
    ev.dx = (int32_t)arg2;
    ev.dy = 0;
    ev.button_mask = (uint8_t)(kind == LIBGUI_EV_BUTTON ? (arg0 & 0xFFULL) : 0U);
    ev.scancode = (uint8_t)(kind == LIBGUI_EV_KEY ? (arg0 & 0xFFULL) : 0U);
    ev.alt = (uint8_t)(kind == LIBGUI_EV_KEY ? (arg1 & 0xFFULL) : 0U);
    if (kind == LIBGUI_EV_MOTION) {
        libgui_pointer_warp(ev.x, ev.y);
    }
    if (kind == LIBGUI_EV_BUTTON) {
        libgui_pointer_set_buttons(ev.button_mask);
    }
    if (libgui_event_post(&ev) != 0) {
        return SYSCALL_ERR_FAULT;
    }
    return SYSCALL_OK;
}

int64_t syscall_dispatch_gui_bridge(uint64_t nr, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4,
                                    uint64_t a5) {
    if (nr == SYSCALL_NR_EVENT) {
        return (int64_t)libgui_bridge_syscall_event(a0, a1, a2, a3);
    }
    if (nr == SYSCALL_NR_SURFACE) {
        return (int64_t)libgui_bridge_syscall_surface(a0, a1, a2, a3, a4, a5);
    }
    return -1;
}

uint64_t libgui_bridge_syscall_surface(uint64_t op, uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint64_t color) {
    int rc;
    if (op == LIBGUI_SURF_PUT) {
        rc = libgui_surface_put(x, y, (uint32_t)color);
        (void)damage_add_rect(x, y, 1ULL, 1ULL);
        return (uint64_t)rc;
    }
    if (op == LIBGUI_SURF_FILL) {
        rc = libgui_surface_fill(x, y, w, h, (uint32_t)color);
        (void)damage_add_rect(x, y, w, h);
        return (uint64_t)rc;
    }
    if (op == LIBGUI_SURF_GET) {
        return (uint64_t)libgui_surface_get(x, y);
    }
    return SYSCALL_ERR_BADNUM;
}
