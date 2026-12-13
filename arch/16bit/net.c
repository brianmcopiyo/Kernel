#include "net.h"
#include "priv.h"
#include "interrupt.h"

static struct net16_frame net16_slot;
static uint16_t net16_rx_total = 0;
static uint16_t net16_tx_total = 0;
static uint16_t net16_ticks = 0;
static uint16_t net16_rtc = 0;
static uint16_t net16_last_status = NET16_STATUS_OK;
static uint16_t net16_pending = 0;

void net16_init(void) {
    uint16_t i;
    net16_slot.length = 0;
    net16_slot.sequence = 0;
    net16_slot.flags = 0;
    net16_slot.status = NET16_STATUS_EMPTY;
    for (i = 0; i < NET16_SLOT_BYTES; i++) {
        net16_slot.data[i] = 0;
    }
    net16_rx_total = 0;
    net16_tx_total = 0;
    net16_ticks = 0;
    net16_rtc = 0;
    net16_last_status = NET16_STATUS_OK;
    net16_pending = 0;
}

uint16_t net16_frame_length(void) {
    return net16_slot.length;
}

uint16_t net16_sequence(void) {
    return net16_slot.sequence;
}

uint16_t net16_flags(void) {
    return net16_slot.flags;
}

uint16_t net16_status(void) {
    return net16_last_status;
}

uint16_t net16_rx_count(void) {
    return net16_rx_total;
}

uint16_t net16_tx_count(void) {
    return net16_tx_total;
}

uint16_t net16_tick_count(void) {
    return net16_ticks;
}

uint16_t net16_rtc_seconds(void) {
    return net16_rtc;
}

int net16_length_ok(uint16_t length) {
    return (length > 0U && length <= NET16_SLOT_BYTES) ? 1 : 0;
}

int net16_buffer_ok(uint32_t linear, uint16_t length) {
    uint32_t end;
    if (!net16_length_ok(length) || length > NET16_FRAME_CAP) {
        return 0;
    }
    if (linear > NET16_BUFFER_LIMIT) {
        return 0;
    }
    end = linear + (uint32_t)length;
    if (end < linear || end - 1U > NET16_BUFFER_LIMIT) {
        return 0;
    }
    if (!interrupt16_linear_ok(linear) || !interrupt16_linear_ok(end - 1U)) {
        return 0;
    }
    return 1;
}

int net16_queue_frame(uint16_t length, uint16_t flags) {
    uint16_t i;
    if (priv16_is_user() && !priv16_segment_allowed(0x1000U, length)) {
        net16_last_status = NET16_STATUS_DENIED;
        return -1;
    }
    if (!net16_buffer_ok(0x10000UL, length)) {
        net16_last_status = NET16_STATUS_RANGE;
        return -1;
    }
    if (!net16_length_ok(length)) {
        net16_last_status = NET16_STATUS_BADLEN;
        return -1;
    }
    if (net16_pending) {
        net16_last_status = NET16_STATUS_RANGE;
        return -1;
    }
    net16_slot.length = length;
    net16_slot.sequence = (uint16_t)(net16_slot.sequence + 1U);
    net16_slot.flags = flags;
    net16_slot.status = NET16_STATUS_OK;
    for (i = 0; i < length; i++) {
        net16_slot.data[i] = (uint8_t)(0xA0U + i);
    }
    net16_pending = 1;
    net16_rx_total = (uint16_t)(net16_rx_total + 1U);
    net16_last_status = NET16_STATUS_OK;
    return 0;
}

int net16_send_frame(void) {
    if (priv16_is_user()) {
        net16_last_status = NET16_STATUS_DENIED;
        return -1;
    }
    if (!net16_pending || net16_slot.length == 0U) {
        net16_last_status = NET16_STATUS_EMPTY;
        return -1;
    }
    net16_tx_total = (uint16_t)(net16_tx_total + 1U);
    net16_pending = 0;
    net16_slot.status = NET16_STATUS_OK;
    net16_last_status = NET16_STATUS_OK;
    return 0;
}

int net16_tick(void) {
    net16_ticks = (uint16_t)(net16_ticks + 1U);
    net16_last_status = NET16_STATUS_OK;
    return 0;
}

int net16_rtc_step(uint16_t seconds) {
    if (priv16_is_user()) {
        net16_last_status = NET16_STATUS_DENIED;
        return -1;
    }
    if (seconds > (uint16_t)(0xFFFFU - net16_rtc)) {
        net16_rtc = 0xFFFFU;
    } else {
        net16_rtc = (uint16_t)(net16_rtc + seconds);
    }
    net16_last_status = NET16_STATUS_OK;
    return 0;
}

const struct net16_frame *net16_current(void) {
    return &net16_slot;
}

int net16_self_test(void) {
    net16_init();
    if (!net16_buffer_ok(0x10000UL, 16U)) {
        return -1;
    }
    if (net16_buffer_ok(0xFFFF0UL, 32U)) {
        return -1;
    }
    if (net16_queue_frame(8U, 0x0001U) != 0) {
        return -1;
    }
    if (net16_send_frame() != 0 || net16_tx_count() == 0U) {
        return -1;
    }
    if (net16_tick() != 0 || net16_rtc_step(2U) != 0 || net16_rtc_seconds() != 2U) {
        return -1;
    }
    if (net16_length_ok(0U) || !net16_length_ok(NET16_SLOT_BYTES) || net16_length_ok(NET16_SLOT_BYTES + 1U)) {
        return -1;
    }
    if (net16_queue_frame(8U, 0U) != 0) {
        return -1;
    }
    if (net16_queue_frame(8U, 0U) == 0) {
        return -1;
    }
    return 0;
}
