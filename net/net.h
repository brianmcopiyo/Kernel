#ifndef NET_NET_H
#define NET_NET_H

#include <stddef.h>
#include <stdint.h>
#include "diag.h"

int net_init(void);
int net_ready(void);
void net_get_mac(uint8_t mac[6]);
void net_get_ip(uint8_t ip[4]);
int net_ping(const uint8_t ip[4]);
int net_udp_send(const uint8_t ip[4], uint16_t src_port, uint16_t dst_port, const void *data, size_t len);
int net_http_get(const uint8_t ip[4], uint16_t port, const char *path, char *out, size_t cap, size_t *out_len, int *out_status);
void net_get_diag_stats(struct net_diag_stats *out);
uint64_t net_get_socket_count(void);
int net_diag_ready(void);

#endif
