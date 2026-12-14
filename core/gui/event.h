#ifndef CORE_GUI_EVENT_H
#define CORE_GUI_EVENT_H

#include <stdint.h>

#define GUI_EV_NONE 0U
#define GUI_EV_MOTION 1U
#define GUI_EV_BUTTON 2U
#define GUI_EV_KEY 3U
#define GUI_EV_PUSH_MOTION 4U
#define GUI_EV_PUSH_BUTTON 5U
#define GUI_EV_POLL 6U

#define GUI_EVENT_CAP 64U

struct gui_event {
    uint32_t type;
    int32_t x;
    int32_t y;
    int32_t dx;
    int32_t dy;
    uint8_t button_mask;
    uint8_t scancode;
    uint8_t alt;
};

typedef struct gui_event gui_event_t;

void gui_event_queue_init(void);
int gui_event_post(const struct gui_event *event);
int gui_event_poll(struct gui_event *out);
uint32_t gui_event_queued(void);

#endif
