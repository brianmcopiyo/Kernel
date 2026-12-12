#ifndef NET_DIAG_H
#define NET_DIAG_H

#include <stddef.h>
#include <stdint.h>

#define NET_DIAG_SOCKET_CAP 16U
#define NET_DIAG_SOCK_FREE 0U
#define NET_DIAG_SOCK_UDP 1U
#define NET_DIAG_SOCK_TCP 2U
#define NET_DIAG_SOCK_ARP 3U

struct net_diag_socket {
    uint8_t used;
    uint8_t proto;
    uint16_t local_port;
    uint16_t remote_port;
    uint8_t remote_ip[4];
    uint64_t tx_bytes;
    uint64_t rx_bytes;
};

struct net_diag_stats {
    uint64_t rx_packets;
    uint64_t tx_packets;
    uint64_t rx_bytes;
    uint64_t tx_bytes;
    uint64_t arp_entries;
    uint64_t socket_count;
    uint32_t link_up;
    uint32_t ring_size;
};

void net_diag_init(void);
void net_diag_set_link(uint32_t up);
void net_diag_note_rx(size_t bytes);
void net_diag_note_tx(size_t bytes);
void net_diag_note_arp(void);
int net_diag_socket_open(uint8_t proto, uint16_t local_port, const uint8_t remote_ip[4], uint16_t remote_port);
int net_diag_socket_close(uint32_t index);
uint64_t net_diag_socket_count(void);
const struct net_diag_socket *net_diag_socket_get(uint32_t index);
void net_diag_get_stats(struct net_diag_stats *out);
int net_diag_self_test(void);

#endif
