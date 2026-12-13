#ifndef ARCH_32BIT_NET_H
#define ARCH_32BIT_NET_H

#include <stdint.h>
#include "width.h"

#define NET32_RING_CAP 8U
#define NET32_SOCKET_CAP 8U
#define NET32_FRAME_BYTES 64U

#define NET32_SOCK_FREE 0U
#define NET32_SOCK_UDP 1U
#define NET32_SOCK_TCP 2U

#define NET32_STATUS_OK 0U
#define NET32_STATUS_FULL 1U
#define NET32_STATUS_DENIED 2U
#define NET32_STATUS_BADIDX 3U
#define NET32_STATUS_NOSOCK 4U

struct net32_desc {
    uint32_t address;
    uint16_t length;
    uint16_t flags;
    uint8_t owned;
    uint8_t status;
};

struct net32_socket {
    uint8_t used;
    uint8_t proto;
    uint16_t local_port;
    uint16_t remote_port;
    uint32_t remote_ip;
    uint32_t bytes;
};

void net32_init(void);
uint32_t net32_rx_packets(void);
uint32_t net32_tx_packets(void);
uint32_t net32_link_up(void);
uint32_t net32_ipv4_addr(void);
uint32_t net32_mac_lo(void);
uint32_t net32_socket_count(void);
uint32_t net32_ring_depth(void);
uint32_t net32_status(void);
uint32_t net32_pci_devices(void);
uint32_t net32_uptime_ticks(void);
int net32_length_ok(uint16_t length);
int net32_queue_rx(uint16_t length);
int net32_queue_tx(uint16_t length);
int net32_process(void);
int net32_socket_open(uint8_t proto, uint16_t local_port, uint32_t remote_ip, uint16_t remote_port);
int net32_socket_close(uint32_t index);
const struct net32_socket *net32_socket_get(uint32_t index);
int net32_bus_scan(void);
int net32_tick(void);
int net32_self_test(void);

#endif
