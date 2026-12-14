#include "event.h"

static struct gui_event ev_ring[GUI_EVENT_CAP];
static uint32_t ev_head;
static uint32_t ev_tail;

void gui_event_queue_init(void) {
    ev_head = 0U;
    ev_tail = 0U;
}

int gui_event_post(const struct gui_event *event) {
    uint32_t next;
    if (event == 0) {
        return -1;
    }
    next = (ev_head + 1U) % GUI_EVENT_CAP;
    if (next == ev_tail) {
        return -1;
    }
    ev_ring[ev_head] = *event;
    ev_head = next;
    return 0;
}

int gui_event_poll(struct gui_event *out) {
    if (out == 0 || ev_tail == ev_head) {
        return 0;
    }
    *out = ev_ring[ev_tail];
    ev_tail = (ev_tail + 1U) % GUI_EVENT_CAP;
    return 1;
}

uint32_t gui_event_queued(void) {
    if (ev_head >= ev_tail) {
        return ev_head - ev_tail;
    }
    return (GUI_EVENT_CAP - ev_tail) + ev_head;
}
