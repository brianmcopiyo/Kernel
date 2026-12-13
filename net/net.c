#include "internal.h"

uint8_t local_mac[6];
uint8_t local_ip[4] = {10, 0, 2, 15};
uint8_t local_mask[4] = {255, 255, 255, 0};
uint8_t gateway_ip[4] = {10, 0, 2, 2};
struct arp_entry arp_table[NET_ARP_MAX];
uint16_t ip_ident = 1;
uint16_t next_port = 49152;
int network_ready = 0;

uint8_t tcp_rx[TCP_RX_MAX];
size_t tcp_rx_len = 0;
uint32_t tcp_local_seq = 0;
uint32_t tcp_remote_seq = 0;
uint16_t tcp_local_port = 0;
uint16_t tcp_remote_port = 0;
uint8_t tcp_remote_ip[4];
int tcp_connected = 0;
int tcp_syn_acked = 0;
int tcp_peer_fin = 0;
int tcp_reset = 0;
uint32_t tcp_acked_seq = 0;
int ping_reply = 0;
uint16_t ping_ident = 0x4B52U;
uint16_t ping_seq = 1;

int net_init(void) {
    network_ready = 0;
    net_diag_init();
    if (e1000_init() != 0) {
        return -1;
    }
    e1000_get_mac(local_mac);
    for (size_t i = 0; i < NET_ARP_MAX; i++) {
        arp_table[i].used = 0;
    }
    network_ready = 1;
    net_diag_set_link(1U);
    return 0;
}

int net_ready(void) {
    return network_ready && e1000_ready();
}

void net_get_mac(uint8_t mac[6]) {
    copy_bytes(mac, local_mac, 6);
}

void net_get_ip(uint8_t ip[4]) {
    copy_bytes(ip, local_ip, 4);
}

int net_ping(const uint8_t ip[4]) {
    if (!net_ready() || resolve_route(ip) != 0) {
        return -1;
    }
    uint8_t pkt[16];
    pkt[0] = 8;
    pkt[1] = 0;
    write_be16(pkt + 2, 0);
    write_be16(pkt + 4, ping_ident);
    write_be16(pkt + 6, ping_seq++);
    pkt[8] = 'p';
    pkt[9] = 'i';
    pkt[10] = 'n';
    pkt[11] = 'g';
    pkt[12] = 0;
    pkt[13] = 0;
    pkt[14] = 0;
    pkt[15] = 0;
    write_be16(pkt + 2, ipv4_checksum(pkt, sizeof(pkt)));
    ping_reply = 0;
    if (send_ipv4(ip, IP_PROTO_ICMP, pkt, sizeof(pkt)) != 0) {
        return -1;
    }
    for (uint32_t attempt = 0; attempt < 400U; attempt++) {
        net_pause();
        if (ping_reply) {
            return 0;
        }
    }
    return -1;
}

int net_udp_send(const uint8_t ip[4], uint16_t src_port, uint16_t dst_port, const void *data, size_t len) {
    if (!net_ready() || data == 0 || resolve_route(ip) != 0) {
        return -1;
    }
    uint8_t pkt[NET_FRAME_MAX];
    if (len > sizeof(pkt) - 8U) {
        return -1;
    }
    write_be16(pkt + 0, src_port);
    write_be16(pkt + 2, dst_port);
    write_be16(pkt + 4, (uint16_t)(8U + len));
    write_be16(pkt + 6, 0);
    copy_bytes(pkt + 8, data, len);
    write_be16(pkt + 6, transport_checksum(local_ip, ip, IP_PROTO_UDP, pkt, 8U + len));
    (void)net_diag_socket_open(NET_DIAG_SOCK_UDP, src_port, ip, dst_port);
    return send_ipv4(ip, IP_PROTO_UDP, pkt, 8U + len);
}

void net_get_diag_stats(struct net_diag_stats *out) {
    net_diag_get_stats(out);
    if (out) {
        out->link_up = net_ready() ? 1U : 0U;
    }
}

uint64_t net_get_socket_count(void) {
    return net_diag_socket_count();
}

int net_diag_ready(void) {
    return net_ready();
}
