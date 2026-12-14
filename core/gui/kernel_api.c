#include "kernel_api.h"
#include "../gui.h"
#include "../syscall.h"
#include "surface.h"
#include "../../drivers/gpu/framebuffer.h"
#include "../../drivers/input/ps2_keyboard.h"
#include "../../drivers/input/ps2_mouse.h"
#include "../../libgui/pointer.h"

static int surface_coords_ok(uint64_t x, uint64_t y) {
    struct framebuffer_info fb = framebuffer_get_info();
    if (!fb.ready) {
        return 0;
    }
    return (x < fb.width && y < fb.height) ? 1 : 0;
}

void gui_kernel_api_init(void) {
    gui_event_queue_init();
}

int gui_surface_put_checked(uint64_t x, uint64_t y, uint32_t color) {
    if (!surface_coords_ok(x, y)) {
        return -1;
    }
    if (damage_clip_active() && damage_overflow() == 0U && !damage_intersects(x, y, 1ULL, 1ULL)) {
        return 0;
    }
    framebuffer_put_pixel(x, y, color);
    return 0;
}

uint32_t gui_surface_get_checked(uint64_t x, uint64_t y) {
    if (!surface_coords_ok(x, y)) {
        return 0U;
    }
    return framebuffer_get_pixel(x, y);
}

int gui_surface_fill_checked(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint32_t color) {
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
    if (x + w < x || y + h < y) {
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
            if (dirty == 0) {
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

int gui_surface_damage_checked(uint64_t x, uint64_t y, uint64_t w, uint64_t h) {
    struct framebuffer_info fb = framebuffer_get_info();
    int32_t sw;
    int32_t sh;
    int32_t rx;
    int32_t ry;
    int32_t rw;
    int32_t rh;
    if (!fb.ready || w == 0ULL || h == 0ULL) {
        return -1;
    }
    if (x + w < x || y + h < y) {
        return -1;
    }
    sw = (int32_t)fb.width;
    sh = (int32_t)fb.height;
    rx = (int32_t)x;
    ry = (int32_t)y;
    rw = (int32_t)w;
    rh = (int32_t)h;
    if (sw <= 0 || sh <= 0) {
        return -1;
    }
    if (rx < -sw || ry < -sh || rx > sw || ry > sh) {
        return -1;
    }
    surface_mark_dirty(rx, ry, rw, rh);
    return 0;
}

int gui_surface_size_checked(uint64_t *width, uint64_t *height) {
    struct framebuffer_info fb = framebuffer_get_info();
    if (!fb.ready) {
        return -1;
    }
    if (width != 0) {
        *width = fb.width;
    }
    if (height != 0) {
        *height = fb.height;
    }
    return 0;
}

int64_t gui_syscall_event(uint64_t op, uint64_t arg0, uint64_t arg1, uint64_t arg2) {
    struct gui_event ev;
    struct framebuffer_info fb = framebuffer_get_info();
    if (op == GUI_EV_POLL) {
        if (gui_event_poll(&ev) == 0) {
            return 0;
        }
        return 1;
    }
    if (op == GUI_EV_PUSH_MOTION) {
        int32_t dx = (int32_t)arg0;
        int32_t dy = (int32_t)arg1;
        (void)arg2;
        if (dx < -512 || dx > 512 || dy < -512 || dy > 512) {
            return (int64_t)SYSCALL_ERR_BADPTR;
        }
        ev.type = GUI_EV_MOTION;
        ev.x = libgui_pointer_x() + dx;
        ev.y = libgui_pointer_y() + dy;
        ev.dx = dx;
        ev.dy = dy;
        ev.button_mask = libgui_pointer_buttons_get();
        ev.scancode = 0U;
        ev.alt = 0U;
        (void)libgui_pointer_apply_delta(dx, dy);
        if (gui_event_post(&ev) != 0) {
            return (int64_t)SYSCALL_ERR_FAULT;
        }
        return (int64_t)SYSCALL_OK;
    }
    if (op == GUI_EV_PUSH_BUTTON) {
        uint8_t mask = (uint8_t)((uint32_t)arg0 & 0x7U);
        uint8_t cur = libgui_pointer_buttons_get();
        uint8_t next = arg1 != 0ULL ? (uint8_t)(cur | mask) : (uint8_t)(cur & (uint8_t)(~mask));
        (void)arg2;
        ev.type = GUI_EV_BUTTON;
        ev.x = libgui_pointer_x();
        ev.y = libgui_pointer_y();
        ev.dx = 0;
        ev.dy = 0;
        ev.button_mask = next;
        ev.scancode = 0U;
        ev.alt = 0U;
        libgui_pointer_set_buttons(ev.button_mask);
        if (gui_event_post(&ev) != 0) {
            return (int64_t)SYSCALL_ERR_FAULT;
        }
        return (int64_t)SYSCALL_OK;
    }
    if (op == GUI_EV_MOTION) {
        int32_t dx = (int32_t)arg2;
        int32_t x = (int32_t)arg0;
        int32_t y = (int32_t)arg1;
        if (dx < -512 || dx > 512) {
            return (int64_t)SYSCALL_ERR_BADPTR;
        }
        if (fb.ready) {
            if (x < -((int32_t)fb.width) || y < -((int32_t)fb.height) || x > (int32_t)fb.width ||
                y > (int32_t)fb.height) {
                return (int64_t)SYSCALL_ERR_BADPTR;
            }
        }
        ev.type = GUI_EV_MOTION;
        ev.x = x;
        ev.y = y;
        ev.dx = dx;
        ev.dy = 0;
        ev.button_mask = 0U;
        ev.scancode = 0U;
        ev.alt = 0U;
        libgui_pointer_warp(ev.x, ev.y);
        if (gui_event_post(&ev) != 0) {
            return (int64_t)SYSCALL_ERR_FAULT;
        }
        return (int64_t)SYSCALL_OK;
    }
    if (op == GUI_EV_BUTTON) {
        uint32_t mask = (uint32_t)arg0 & 0x7U;
        ev.type = GUI_EV_BUTTON;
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
        if (gui_event_post(&ev) != 0) {
            return (int64_t)SYSCALL_ERR_FAULT;
        }
        return (int64_t)SYSCALL_OK;
    }
    if (op == GUI_EV_KEY) {
        ev.type = GUI_EV_KEY;
        ev.x = 0;
        ev.y = 0;
        ev.dx = 0;
        ev.dy = 0;
        ev.button_mask = 0U;
        ev.scancode = (uint8_t)(arg0 & 0xFFULL);
        ev.alt = (uint8_t)(arg1 & 0xFFULL);
        (void)arg2;
        if (gui_event_post(&ev) != 0) {
            return (int64_t)SYSCALL_ERR_FAULT;
        }
        return (int64_t)SYSCALL_OK;
    }
    return (int64_t)SYSCALL_ERR_BADNUM;
}

int64_t gui_syscall_surface(uint64_t op, uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint64_t color) {
    struct framebuffer_info fb = framebuffer_get_info();
    int32_t sw;
    int32_t sh;
    int32_t rx;
    int32_t ry;
    int32_t rw;
    int32_t rh;
    if (!fb.ready) {
        return (int64_t)SYSCALL_ERR_BADPTR;
    }
    sw = (int32_t)fb.width;
    sh = (int32_t)fb.height;
    if (sw <= 0 || sh <= 0) {
        return (int64_t)SYSCALL_ERR_BADPTR;
    }
    rx = (int32_t)x;
    ry = (int32_t)y;
    rw = (int32_t)w;
    rh = (int32_t)h;
    if (op == GUI_SURF_GET) {
        if (!surface_coords_ok(x, y)) {
            return (int64_t)SYSCALL_ERR_BADPTR;
        }
        return (int64_t)gui_surface_get_checked(x, y);
    }
    if (op == GUI_SURF_PUT) {
        if (!surface_coords_ok(x, y)) {
            return (int64_t)SYSCALL_ERR_BADPTR;
        }
        if (gui_surface_put_checked(x, y, (uint32_t)color) != 0) {
            return (int64_t)SYSCALL_ERR_BADPTR;
        }
        surface_mark_dirty(rx, ry, 1, 1);
        return (int64_t)SYSCALL_OK;
    }
    if (rw <= 0 || rh <= 0) {
        return (int64_t)SYSCALL_ERR_BADPTR;
    }
    if (rx < -sw || ry < -sh || rx > sw || ry > sh) {
        return (int64_t)SYSCALL_ERR_BADPTR;
    }
    if (op == GUI_SURF_FILL) {
        if (gui_surface_fill_checked(x, y, w, h, (uint32_t)color) != 0) {
            return (int64_t)SYSCALL_ERR_BADPTR;
        }
        surface_mark_dirty(rx, ry, rw, rh);
        return (int64_t)SYSCALL_OK;
    }
    if (op == GUI_SURF_DAMAGE) {
        if (gui_surface_damage_checked(x, y, w, h) != 0) {
            return (int64_t)SYSCALL_ERR_BADPTR;
        }
        return (int64_t)SYSCALL_OK;
    }
    return (int64_t)SYSCALL_ERR_BADNUM;
}

void gui_kernel_input_drain(void) {
    ps2_mouse_drain();
    ps2_keyboard_drain();
}

void gui_kernel_idle_step(void) {
    if (gui_desktop_active()) {
        gui_desktop_idle_step();
        ps2_keyboard_drain();
        return;
    }
    gui_kernel_input_drain();
}
