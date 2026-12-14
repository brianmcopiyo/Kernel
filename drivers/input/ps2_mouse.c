#include "ps2_mouse.h"
#include "../../arch/x86_64/io.h"
#include "../../arch/x86_64/pic.h"
#include "../../core/gui/event.h"

#define PS2_DATA_PORT 0x60U
#define PS2_STATUS_PORT 0x64U
#define PS2_STATUS_OBF 0x01U
#define PS2_STATUS_IBF 0x02U
#define PS2_STATUS_AUX 0x20U
#define PS2_IRQ_CASCADE 2U

struct mouse_event {
    int32_t dx;
    int32_t dy;
    uint8_t buttons;
};

static volatile uint32_t ev_head;
static volatile uint32_t ev_tail;
static struct mouse_event ev_queue[32];
static uint8_t packet[3];
static uint8_t packet_index;
static int mouse_ready;
static int32_t pos_x;
static int32_t pos_y;
static uint8_t buttons;

static void ps2_wait_write(void) {
    uint32_t i;
    for (i = 0U; i < 100000U; i++) {
        if ((port_inb(PS2_STATUS_PORT) & PS2_STATUS_IBF) == 0U) {
            return;
        }
    }
}

static void ps2_wait_read(void) {
    uint32_t i;
    for (i = 0U; i < 100000U; i++) {
        if ((port_inb(PS2_STATUS_PORT) & PS2_STATUS_OBF) != 0U) {
            return;
        }
    }
}

static void ps2_write_cmd(uint8_t cmd) {
    ps2_wait_write();
    port_outb(PS2_STATUS_PORT, cmd);
}

static void ps2_write_data(uint8_t data) {
    ps2_wait_write();
    port_outb(PS2_DATA_PORT, data);
}

static uint8_t ps2_read_data(void) {
    ps2_wait_read();
    return port_inb(PS2_DATA_PORT);
}

static void ps2_mouse_cmd(uint8_t cmd) {
    ps2_write_cmd(0xD4U);
    ps2_write_data(cmd);
    (void)ps2_read_data();
}

void ps2_mouse_init(void) {
    uint8_t status;
    ev_head = 0U;
    ev_tail = 0U;
    packet_index = 0U;
    mouse_ready = 0;
    pos_x = 0;
    pos_y = 0;
    buttons = 0U;
    while ((port_inb(PS2_STATUS_PORT) & PS2_STATUS_OBF) != 0U) {
        (void)port_inb(PS2_DATA_PORT);
    }
    ps2_write_cmd(0xA8U);
    ps2_write_cmd(0x20U);
    status = ps2_read_data();
    status = (uint8_t)(status | 0x02U | 0x01U);
    status = (uint8_t)(status & (uint8_t)~0x20U);
    ps2_write_cmd(0x60U);
    ps2_write_data(status);
    ps2_mouse_cmd(0xF6U);
    ps2_mouse_cmd(0xF4U);
    mouse_ready = 1;
    pic_clear_mask(PS2_IRQ_CASCADE);
    pic_clear_mask(PS2_MOUSE_IRQ);
}

int ps2_mouse_ready(void) {
    return mouse_ready;
}

int32_t ps2_mouse_x(void) {
    return pos_x;
}

int32_t ps2_mouse_y(void) {
    return pos_y;
}

uint8_t ps2_mouse_buttons(void) {
    return buttons;
}

void __attribute__((no_caller_saved_registers)) ps2_mouse_handle_interrupt(void) {
    uint8_t data;
    uint8_t status;
    uint32_t next;
    status = port_inb(PS2_STATUS_PORT);
    if ((status & PS2_STATUS_OBF) == 0U) {
        pic_send_eoi(PS2_MOUSE_IRQ);
        return;
    }
    if ((status & PS2_STATUS_AUX) == 0U) {
        pic_send_eoi(PS2_MOUSE_IRQ);
        return;
    }
    data = port_inb(PS2_DATA_PORT);
    if (packet_index == 0U && (data & 0x08U) == 0U) {
        pic_send_eoi(PS2_MOUSE_IRQ);
        return;
    }
    packet[packet_index] = data;
    packet_index++;
    if (packet_index >= 3U) {
        int32_t dx;
        int32_t dy;
        packet_index = 0U;
        if ((packet[0] & 0xC0U) == 0U) {
            dx = (int32_t)(int8_t)packet[1];
            dy = (int32_t)(int8_t)packet[2];
            dy = -dy;
            next = (ev_head + 1U) % 32U;
            if (next != ev_tail) {
                ev_queue[ev_head].dx = dx;
                ev_queue[ev_head].dy = dy;
                ev_queue[ev_head].buttons = (uint8_t)(packet[0] & 0x07U);
                ev_head = next;
            }
        }
    }
    pic_send_eoi(PS2_MOUSE_IRQ);
}

void ps2_mouse_warp(int32_t x, int32_t y) {
    if (x < 0) {
        x = 0;
    }
    if (y < 0) {
        y = 0;
    }
    pos_x = x;
    pos_y = y;
}

void ps2_mouse_set_coords(int32_t x, int32_t y) {
    ps2_mouse_warp(x, y);
}

void ps2_mouse_drain(void) {
    while (ev_tail != ev_head) {
        struct mouse_event ev = ev_queue[ev_tail];
        struct gui_event ge;
        ev_tail = (ev_tail + 1U) % 32U;
        buttons = ev.buttons;
        ge.type = GUI_EV_MOTION;
        ge.x = pos_x + ev.dx;
        ge.y = pos_y + ev.dy;
        ge.dx = ev.dx;
        ge.dy = ev.dy;
        ge.button_mask = ev.buttons;
        ge.scancode = 0U;
        ge.alt = 0U;
        (void)gui_event_post(&ge);
    }
}
