#ifndef LIBGUI_BRIDGE_H
#define LIBGUI_BRIDGE_H

#include <stdint.h>

#define LIBGUI_EV_NONE 0U
#define LIBGUI_EV_MOTION 1U
#define LIBGUI_EV_BUTTON 2U
#define LIBGUI_EV_KEY 3U
#define LIBGUI_EV_PUSH_MOTION 4U
#define LIBGUI_EV_PUSH_BUTTON 5U
#define LIBGUI_EV_POLL 6U

#define LIBGUI_SURF_PUT 0ULL
#define LIBGUI_SURF_FILL 1ULL
#define LIBGUI_SURF_GET 2ULL
#define LIBGUI_SURF_DAMAGE 3ULL

struct libgui_event {
    uint32_t type;
    int32_t x;
    int32_t y;
    int32_t dx;
    int32_t dy;
    uint8_t button_mask;
    uint8_t scancode;
    uint8_t alt;
};

typedef struct libgui_event libgui_event_t;

void libgui_bridge_init(void);
int libgui_event_post(const struct libgui_event *event);
int libgui_event_poll(struct libgui_event *out);
int libgui_bridge_poll_event(libgui_event_t *out);
typedef struct {
    int32_t x;
    int32_t y;
    int32_t w;
    int32_t h;
    uint32_t color;
} surface_span_cmd_t;

typedef void (*surface_span_sink_fn)(const surface_span_cmd_t *cmd, void *user_ctx);

int libgui_surface_put(uint64_t x, uint64_t y, uint32_t color);
uint32_t libgui_surface_get(uint64_t x, uint64_t y);
int libgui_surface_fill(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint32_t color);
void libgui_surface_emit_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t color,
                              surface_span_sink_fn sink, void *user_ctx);
int libgui_surface_size(uint64_t *width, uint64_t *height);
uint64_t libgui_bridge_syscall_event(uint64_t kind, uint64_t arg0, uint64_t arg1, uint64_t arg2);
uint64_t libgui_bridge_syscall_surface(uint64_t op, uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint64_t color);
int64_t libgui_bridge_syscall_event_checked(uint64_t op, uint64_t arg0, uint64_t arg1, uint64_t arg2);
int64_t libgui_bridge_syscall_surface_checked(uint64_t op, uint64_t x, uint64_t y, uint64_t w, uint64_t h,
                                              uint64_t color);
int64_t syscall_dispatch_gui_bridge(uint64_t nr, uint64_t a0, uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4,
                                    uint64_t a5);
int damage_add_rect(uint64_t x, uint64_t y, uint64_t w, uint64_t h);
int damage_add_span(uint64_t x, uint64_t y, uint64_t w);
void damage_clear(void);
void damage_begin(void);
void damage_end(void);
int damage_clip_active(void);
uint32_t damage_overflow(void);
int damage_intersects(uint64_t x, uint64_t y, uint64_t w, uint64_t h);

#endif
