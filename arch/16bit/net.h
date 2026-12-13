#ifndef ARCH_16BIT_NET_H
#define ARCH_16BIT_NET_H

#include <stdint.h>
#include "width.h"

#define NET16_FRAME_CAP 256U
#define NET16_SLOT_BYTES 32U
#define NET16_BUFFER_LIMIT 0xFFFFFU

#define NET16_STATUS_OK 0U
#define NET16_STATUS_BADLEN 1U
#define NET16_STATUS_DENIED 2U
#define NET16_STATUS_RANGE 3U
#define NET16_STATUS_EMPTY 4U

struct net16_frame {
    uint16_t length;
    uint16_t sequence;
    uint16_t flags;
    uint16_t status;
    uint8_t data[NET16_SLOT_BYTES];
};

void net16_init(void);
uint16_t net16_frame_length(void);
uint16_t net16_sequence(void);
uint16_t net16_flags(void);
uint16_t net16_status(void);
uint16_t net16_rx_count(void);
uint16_t net16_tx_count(void);
uint16_t net16_tick_count(void);
uint16_t net16_rtc_seconds(void);
int net16_buffer_ok(uint32_t linear, uint16_t length);
int net16_length_ok(uint16_t length);
int net16_queue_frame(uint16_t length, uint16_t flags);
int net16_send_frame(void);
int net16_tick(void);
int net16_rtc_step(uint16_t seconds);
const struct net16_frame *net16_current(void);
int net16_self_test(void);

#endif
