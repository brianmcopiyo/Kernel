#include "bridge.h"
#include "../core/gui/kernel_api.h"
#include "../core/gui/event.h"
#include "../core/syscall.h"

static void event_to_libgui(const struct gui_event *src, struct libgui_event *dst) {
    dst->type = src->type;
    dst->x = src->x;
    dst->y = src->y;
    dst->dx = src->dx;
    dst->dy = src->dy;
    dst->button_mask = src->button_mask;
    dst->scancode = src->scancode;
    dst->alt = src->alt;
}

static void event_from_libgui(const struct libgui_event *src, struct gui_event *dst) {
    dst->type = src->type;
    dst->x = src->x;
    dst->y = src->y;
    dst->dx = src->dx;
    dst->dy = src->dy;
    dst->button_mask = src->button_mask;
    dst->scancode = src->scancode;
    dst->alt = src->alt;
}

void libgui_bridge_init(void) {
    gui_kernel_api_init();
}

int libgui_event_post(const struct libgui_event *event) {
    struct gui_event kev;
    if (event == 0) {
        return -1;
    }
    event_from_libgui(event, &kev);
    return gui_event_post(&kev);
}

int libgui_event_poll(struct libgui_event *out) {
    struct gui_event kev;
    if (out == 0) {
        return 0;
    }
    if (gui_event_poll(&kev) == 0) {
        return 0;
    }
    event_to_libgui(&kev, out);
    return 1;
}

int libgui_bridge_poll_event(libgui_event_t *out) {
    return libgui_event_poll(out);
}

int libgui_surface_put(uint64_t x, uint64_t y, uint32_t color) {
    return gui_surface_put_checked(x, y, color);
}

uint32_t libgui_surface_get(uint64_t x, uint64_t y) {
    return gui_surface_get_checked(x, y);
}

void libgui_surface_emit_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color,
                              surface_span_sink_fn sink, void *user_ctx) {
    surface_span_cmd_t cmd;
    if (w <= 0 || h <= 0 || sink == 0) {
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
    return gui_surface_fill_checked(x, y, w, h, color);
}

int libgui_surface_size(uint64_t *width, uint64_t *height) {
    return gui_surface_size_checked(width, height);
}

int64_t libgui_bridge_syscall_event_checked(uint64_t op, uint64_t arg0, uint64_t arg1, uint64_t arg2) {
    return gui_syscall_event(op, arg0, arg1, arg2);
}

int64_t libgui_bridge_syscall_surface_checked(uint64_t op, uint64_t x, uint64_t y, uint64_t w, uint64_t h,
                                              uint64_t color) {
    return gui_syscall_surface(op, x, y, w, h, color);
}

uint64_t libgui_bridge_syscall_event(uint64_t kind, uint64_t arg0, uint64_t arg1, uint64_t arg2) {
    int64_t rc = gui_syscall_event(kind, arg0, arg1, arg2);
    if (rc < 0) {
        return SYSCALL_ERR_BADNUM;
    }
    return (uint64_t)rc;
}

uint64_t libgui_bridge_syscall_surface(uint64_t op, uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint64_t color) {
    int64_t rc = gui_syscall_surface(op, x, y, w, h, color);
    if (rc < 0) {
        return SYSCALL_ERR_BADNUM;
    }
    return (uint64_t)rc;
}

int64_t syscall_dispatch_gui_bridge(uint64_t nr, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4,
                                    uint64_t a5) {
    if (nr == SYSCALL_NR_EVENT) {
        return gui_syscall_event(a0, a1, a2, a3);
    }
    if (nr == SYSCALL_NR_SURFACE) {
        return gui_syscall_surface(a0, a1, a2, a3, a4, a5);
    }
    return (int64_t)SYSCALL_ERR_BADNUM;
}
