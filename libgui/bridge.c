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

static int surface_coords_valid(uint64_t x, uint64_t y) {
    struct framebuffer_info fb = framebuffer_get_info();
    if (!fb.ready) {
        return 0;
    }
    return (x < fb.width && y < fb.height) ? 1 : 0;
}

int libgui_surface_put(uint64_t x, uint64_t y, uint32_t color) {
    if (!surface_coords_valid(x, y)) {
        return -1;
    }
    if (damage_clip_active() && damage_overflow() == 0U && !damage_intersects(x, y, 1ULL, 1ULL)) {
        return 0;
    }
    framebuffer_put_pixel(x, y, color);
    return 0;
}

uint32_t libgui_surface_get(uint64_t x, uint64_t y) {
    if (!surface_coords_valid(x, y)) {
        return 0U;
    }
    return framebuffer_get_pixel(x, y);
}

void libgui_surface_emit_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color,
                              surface_span_sink_fn sink, void *user_ctx) {
    surface_span_cmd_t cmd;
    if (w <= 0 || h <= 0 || !sink) {
        return;
    }
    cmd.x = x;
    cmd.y = y;
    cmd.w = w;
    cmd.h = h;
    cmd.color = color;
    sink(&cmd, user_ctx);
}

int libgui_surface_fill(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint32_t color) {
    struct gui_rect req;
    struct framebuffer_info fb = framebuffer_get_info();
    uint32_t i;
    uint32_t n;
    if (!fb.ready || w == 0ULL || h == 0ULL) {
        return -1;
    }
    if (x >= fb.width || y >= fb.height) {
        return -1;
    }
    if (x + w > fb.width) {
        w = fb.width - x;
    }
    if (y + h > fb.height) {
        h = fb.height - y;
    }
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

int64_t libgui_bridge_syscall_event_checked(uint64_t op, uint64_t arg0, uint64_t arg1, uint64_t arg2) {
    struct libgui_event ev;
    struct framebuffer_info fb = framebuffer_get_info();
    if (op == LIBGUI_EV_POLL) {
        if (libgui_bridge_poll_event(&ev) == 0) {
            return 0;
        }
        return 1;
    }
    if (op == LIBGUI_EV_PUSH_MOTION) {
        int32_t dx = (int32_t)arg0;
        int32_t dy = (int32_t)arg1;
        (void)arg2;
        if (dx < -512 || dx > 512 || dy < -512 || dy > 512) {
            return -1;
        }
        ev.type = LIBGUI_EV_MOTION;
        ev.x = libgui_pointer_x() + dx;
        ev.y = libgui_pointer_y() + dy;
        ev.dx = dx;
        ev.dy = dy;
        ev.button_mask = libgui_pointer_buttons_get();
        ev.scancode = 0U;
        ev.alt = 0U;
        (void)libgui_pointer_apply_delta(dx, dy);
        if (libgui_event_post(&ev) != 0) {
            return (int64_t)SYSCALL_ERR_FAULT;
        }
        return (int64_t)SYSCALL_OK;
    }
    if (op == LIBGUI_EV_PUSH_BUTTON) {
        uint8_t mask = (uint8_t)((uint32_t)arg0 & 0x7U);
        uint8_t cur = libgui_pointer_buttons_get();
        uint8_t next;
        (void)arg2;
        next = arg1 != 0ULL ? (uint8_t)(cur | mask) : (uint8_t)(cur & (uint8_t)(~mask));
        ev.type = LIBGUI_EV_BUTTON;
        ev.x = libgui_pointer_x();
        ev.y = libgui_pointer_y();
        ev.dx = 0;
        ev.dy = 0;
        ev.button_mask = next;
        ev.scancode = 0U;
        ev.alt = 0U;
        libgui_pointer_set_buttons(ev.button_mask);
        if (libgui_event_post(&ev) != 0) {
            return (int64_t)SYSCALL_ERR_FAULT;
        }
        return (int64_t)SYSCALL_OK;
    }
    if (op == LIBGUI_EV_MOTION) {
        int32_t dx = (int32_t)arg2;
        int32_t x = (int32_t)arg0;
        int32_t y = (int32_t)arg1;
        if (dx < -512 || dx > 512) {
            return -1;
        }
        if (fb.ready) {
            if (x < -((int32_t)fb.width) || y < -((int32_t)fb.height) || x > (int32_t)fb.width ||
                y > (int32_t)fb.height) {
                return -1;
            }
        }
        ev.type = LIBGUI_EV_MOTION;
        ev.x = x;
        ev.y = y;
        ev.dx = dx;
        ev.dy = 0;
        ev.button_mask = 0U;
        ev.scancode = 0U;
        ev.alt = 0U;
        libgui_pointer_warp(ev.x, ev.y);
        if (libgui_event_post(&ev) != 0) {
            return (int64_t)SYSCALL_ERR_FAULT;
        }
        return (int64_t)SYSCALL_OK;
    }
    if (op == LIBGUI_EV_BUTTON) {
        uint32_t mask = (uint32_t)arg0 & 0x7U;
        ev.type = LIBGUI_EV_BUTTON;
        ev.x = 0;
        ev.y = 0;
        ev.dx = 0;
        ev.dy = 0;
        ev.button_mask = (uint8_t)mask;
        ev.scancode = 0U;
        ev.alt = 0U;
        (void)arg1;
        (void)arg2;
        libgui_pointer_set_buttons(ev.button_mask);
        if (libgui_event_post(&ev) != 0) {
            return (int64_t)SYSCALL_ERR_FAULT;
        }
        return (int64_t)SYSCALL_OK;
    }
    if (op == LIBGUI_EV_KEY) {
        ev.type = LIBGUI_EV_KEY;
        ev.x = 0;
        ev.y = 0;
        ev.dx = 0;
        ev.dy = 0;
        ev.button_mask = 0U;
        ev.scancode = (uint8_t)(arg0 & 0xFFULL);
        ev.alt = (uint8_t)(arg1 & 0xFFULL);
        (void)arg2;
        if (libgui_event_post(&ev) != 0) {
            return (int64_t)SYSCALL_ERR_FAULT;
        }
        return (int64_t)SYSCALL_OK;
    }
    return -1;
}

int64_t libgui_bridge_syscall_surface_checked(uint64_t op, uint64_t x, uint64_t y, uint64_t w, uint64_t h,
                                              uint64_t color) {
    struct framebuffer_info fb = framebuffer_get_info();
    int32_t sw;
    int32_t sh;
    int32_t rx;
    int32_t ry;
    int32_t rw;
    int32_t rh;
    if (!fb.ready) {
        return -1;
    }
    sw = (int32_t)fb.width;
    sh = (int32_t)fb.height;
    if (sw <= 0 || sh <= 0) {
        return -1;
    }
    rx = (int32_t)x;
    ry = (int32_t)y;
    rw = (int32_t)w;
    rh = (int32_t)h;
    if (op == LIBGUI_SURF_GET) {
        if (!surface_coords_valid(x, y)) {
            return -1;
        }
        return (int64_t)libgui_surface_get(x, y);
    }
    if (op == LIBGUI_SURF_PUT) {
        if (!surface_coords_valid(x, y)) {
            return -1;
        }
        if (libgui_surface_put(x, y, (uint32_t)color) != 0) {
            return -1;
        }
        surface_mark_dirty(rx, ry, 1, 1);
        return 0;
    }
    if (rw <= 0 || rh <= 0) {
        return -1;
    }
    if (rx < -sw || ry < -sh || rx > sw || ry > sh) {
        return -1;
    }
    if (op == LIBGUI_SURF_FILL) {
        if (libgui_surface_fill(x, y, w, h, (uint32_t)color) != 0) {
            return -1;
        }
        surface_mark_dirty(rx, ry, rw, rh);
        return 0;
    }
    if (op == LIBGUI_SURF_DAMAGE) {
        surface_mark_dirty(rx, ry, rw, rh);
        return 0;
    }
    return -1;
}

uint64_t libgui_bridge_syscall_event(uint64_t kind, uint64_t arg0, uint64_t arg1, uint64_t arg2) {
    int64_t rc = libgui_bridge_syscall_event_checked(kind, arg0, arg1, arg2);
    if (rc < 0) {
        return SYSCALL_ERR_BADNUM;
    }
    return (uint64_t)rc;
}

uint64_t libgui_bridge_syscall_surface(uint64_t op, uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint64_t color) {
    int64_t rc = libgui_bridge_syscall_surface_checked(op, x, y, w, h, color);
    if (rc < 0 && op != LIBGUI_SURF_GET) {
        return SYSCALL_ERR_BADNUM;
    }
    if (rc < 0) {
        return SYSCALL_ERR_BADNUM;
    }
    return (uint64_t)rc;
}

int64_t syscall_dispatch_gui_bridge(uint64_t nr, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4,
                                    uint64_t a5) {
    if (nr == SYSCALL_NR_EVENT) {
        return libgui_bridge_syscall_event_checked(a0, a1, a2, a3);
    }
    if (nr == SYSCALL_NR_SURFACE) {
        return libgui_bridge_syscall_surface_checked(a0, a1, a2, a3, a4, a5);
    }
    return -1;
}
