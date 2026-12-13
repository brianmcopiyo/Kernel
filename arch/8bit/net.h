#ifndef ARCH_8BIT_NET_H
#define ARCH_8BIT_NET_H

#include <stdint.h>
#include "width.h"

#define NET8_FRAME_CAP 16U

#define NET8_LSR_DR 0x01U
#define NET8_LSR_OE 0x02U
#define NET8_LSR_FE 0x04U
#define NET8_LSR_THRE 0x20U
#define NET8_LSR_TEMT 0x40U

#define NET8_STATUS_OK 0U
#define NET8_STATUS_FULL 1U
#define NET8_STATUS_EMPTY 2U
#define NET8_STATUS_DENIED 3U
#define NET8_STATUS_FRAMING 4U
#define NET8_STATUS_OVERRUN 5U

void net8_init(void);
uint8_t net8_rx_count(void);
uint8_t net8_tx_count(void);
uint8_t net8_frame_len(void);
uint8_t net8_line_status(void);
uint8_t net8_status(void);
uint8_t net8_uptime(void);
uint8_t net8_command_count(void);
int net8_length_ok(uint8_t length);
int net8_push_rx(uint8_t value);
int net8_pop_rx(uint8_t *out);
int net8_push_tx(uint8_t value);
int net8_tick(void);
int net8_command_step(void);
const uint8_t *net8_frame(void);
int net8_self_test(void);

#endif
