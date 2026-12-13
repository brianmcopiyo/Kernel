#ifndef NET_INTERNAL_H
#define NET_INTERNAL_H

#include "net.h"
#include "diag.h"
#include "../drivers/net/e1000.h"
#include "../arch/x86_64/cpu.h"
#include "../arch/x86_64/pit.h"

#define ETH_TYPE_ARP  0x0806U
#define ETH_TYPE_IPV4 0x0800U
#define IP_PROTO_ICMP 1U
#define IP_PROTO_TCP  6U
#define IP_PROTO_UDP  17U
#define ARP_REQUEST 1U
#define ARP_REPLY 2U
#define TCP_FIN 0x01U
#define TCP_SYN 0x02U
#define TCP_RST 0x04U
#define TCP_PSH 0x08U
#define TCP_ACK 0x10U
#define NET_FRAME_MAX 1518U
#define NET_ARP_MAX 8U
#define TCP_RX_MAX 8192U

struct arp_entry {
    uint8_t ip[4];
    uint8_t mac[6];
    int used;
};

extern uint8_t local_mac[6];
extern uint8_t local_ip[4];
extern uint8_t local_mask[4];
extern uint8_t gateway_ip[4];
extern struct arp_entry arp_table[NET_ARP_MAX];
extern uint16_t ip_ident;
extern uint16_t next_port;
extern int network_ready;
extern uint8_t tcp_rx[TCP_RX_MAX];
extern size_t tcp_rx_len;
extern uint32_t tcp_local_seq;
extern uint32_t tcp_remote_seq;
extern uint16_t tcp_local_port;
extern uint16_t tcp_remote_port;
extern uint8_t tcp_remote_ip[4];
extern int tcp_connected;
extern int tcp_syn_acked;
extern int tcp_peer_fin;
extern int tcp_reset;
extern uint32_t tcp_acked_seq;
extern int ping_reply;
extern uint16_t ping_ident;
extern uint16_t ping_seq;

uint16_t read_be16(const uint8_t *p);
uint32_t read_be32(const uint8_t *p);
void write_be16(uint8_t *p, uint16_t v);
void write_be32(uint8_t *p, uint32_t v);
void copy_bytes(void *dst, const void *src, size_t len);
int bytes_equal(const uint8_t *a, const uint8_t *b, size_t len);
uint16_t checksum_finish(uint32_t sum);
uint32_t checksum_add(uint32_t sum, const uint8_t *data, size_t len);
uint16_t ipv4_checksum(const uint8_t *header, size_t len);
uint16_t transport_checksum(const uint8_t src[4], const uint8_t dst[4], uint8_t proto, const uint8_t *seg, size_t len);
void arp_store(const uint8_t ip[4], const uint8_t mac[6]);
int arp_lookup(const uint8_t ip[4], uint8_t mac[6]);
int send_frame(const uint8_t dst_mac[6], uint16_t eth_type, const uint8_t *payload, size_t len);
int send_arp(uint16_t oper, const uint8_t target_mac[6], const uint8_t target_ip[4], const uint8_t dst_mac[6]);
void next_hop_ip(const uint8_t dst[4], uint8_t hop[4]);
int send_ipv4(const uint8_t dst_ip[4], uint8_t proto, const uint8_t *payload, size_t len);
int send_tcp(uint8_t flags, const uint8_t *data, size_t len, uint32_t seq);
void handle_arp(const uint8_t *pkt, size_t len);
void handle_icmp(const uint8_t *src_ip, const uint8_t *pkt, size_t len);
void handle_tcp(const uint8_t *src_ip, const uint8_t *pkt, size_t len);
void handle_ipv4(const uint8_t *pkt, size_t len);
void net_poll(void);
void net_pause(void);
int arp_resolve(const uint8_t ip[4]);
int resolve_route(const uint8_t dst[4]);
int tcp_wait_flag(int *flag, uint32_t attempts);
int tcp_connect(const uint8_t ip[4], uint16_t port);
int tcp_send_data(const uint8_t *data, size_t len);
void tcp_close(void);
int find_header_end(const char *buf, size_t len, size_t *out_pos);
int parse_content_length(const char *buf, size_t header_len, size_t *out_len, int *found);
int response_complete(void);

#endif
