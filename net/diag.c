#include "diag.h"

static struct net_diag_socket net_diag_socks[NET_DIAG_SOCKET_CAP];
static struct net_diag_stats net_diag_counters;
static uint64_t net_diag_arp = 0;

void net_diag_init(void) {
    uint32_t i;
    for (i = 0; i < NET_DIAG_SOCKET_CAP; i++) {
        net_diag_socks[i].used = 0;
        net_diag_socks[i].proto = NET_DIAG_SOCK_FREE;
        net_diag_socks[i].local_port = 0;
        net_diag_socks[i].remote_port = 0;
        net_diag_socks[i].remote_ip[0] = 0;
        net_diag_socks[i].remote_ip[1] = 0;
        net_diag_socks[i].remote_ip[2] = 0;
        net_diag_socks[i].remote_ip[3] = 0;
        net_diag_socks[i].tx_bytes = 0;
        net_diag_socks[i].rx_bytes = 0;
    }
    net_diag_counters.rx_packets = 0;
    net_diag_counters.tx_packets = 0;
    net_diag_counters.rx_bytes = 0;
    net_diag_counters.tx_bytes = 0;
    net_diag_counters.arp_entries = 0;
    net_diag_counters.socket_count = 0;
    net_diag_counters.link_up = 0;
    net_diag_counters.ring_size = 64U;
    net_diag_arp = 0;
}

void net_diag_set_link(uint32_t up) {
    net_diag_counters.link_up = up;
}

void net_diag_note_rx(size_t bytes) {
    net_diag_counters.rx_packets = net_diag_counters.rx_packets + 1ULL;
    net_diag_counters.rx_bytes = net_diag_counters.rx_bytes + (uint64_t)bytes;
}

void net_diag_note_tx(size_t bytes) {
    net_diag_counters.tx_packets = net_diag_counters.tx_packets + 1ULL;
    net_diag_counters.tx_bytes = net_diag_counters.tx_bytes + (uint64_t)bytes;
}

void net_diag_note_arp(void) {
    net_diag_arp = net_diag_arp + 1ULL;
    net_diag_counters.arp_entries = net_diag_arp;
}

int net_diag_socket_open(uint8_t proto, uint16_t local_port, const uint8_t remote_ip[4], uint16_t remote_port) {
    uint32_t i;
    if (proto != NET_DIAG_SOCK_UDP && proto != NET_DIAG_SOCK_TCP && proto != NET_DIAG_SOCK_ARP) {
        return -1;
    }
    for (i = 0; i < NET_DIAG_SOCKET_CAP; i++) {
        if (!net_diag_socks[i].used) {
            net_diag_socks[i].used = 1;
            net_diag_socks[i].proto = proto;
            net_diag_socks[i].local_port = local_port;
            net_diag_socks[i].remote_port = remote_port;
            if (remote_ip) {
                net_diag_socks[i].remote_ip[0] = remote_ip[0];
                net_diag_socks[i].remote_ip[1] = remote_ip[1];
                net_diag_socks[i].remote_ip[2] = remote_ip[2];
                net_diag_socks[i].remote_ip[3] = remote_ip[3];
            }
            net_diag_socks[i].tx_bytes = 0;
            net_diag_socks[i].rx_bytes = 0;
            net_diag_counters.socket_count = net_diag_counters.socket_count + 1ULL;
            return (int)i;
        }
    }
    return -1;
}

int net_diag_socket_close(uint32_t index) {
    if (index >= NET_DIAG_SOCKET_CAP || !net_diag_socks[index].used) {
        return -1;
    }
    net_diag_socks[index].used = 0;
    net_diag_socks[index].proto = NET_DIAG_SOCK_FREE;
    if (net_diag_counters.socket_count > 0ULL) {
        net_diag_counters.socket_count = net_diag_counters.socket_count - 1ULL;
    }
    return 0;
}

uint64_t net_diag_socket_count(void) {
    return net_diag_counters.socket_count;
}

const struct net_diag_socket *net_diag_socket_get(uint32_t index) {
    if (index >= NET_DIAG_SOCKET_CAP) {
        return 0;
    }
    return &net_diag_socks[index];
}

void net_diag_get_stats(struct net_diag_stats *out) {
    if (!out) {
        return;
    }
    *out = net_diag_counters;
}

int net_diag_self_test(void) {
    uint8_t ip[4] = {10, 0, 2, 2};
    int sock;
    struct net_diag_stats stats;
    net_diag_init();
    net_diag_note_tx(64);
    net_diag_note_rx(64);
    net_diag_note_arp();
    sock = net_diag_socket_open(NET_DIAG_SOCK_UDP, 49152U, ip, 9U);
    if (sock < 0) {
        return -1;
    }
    net_diag_get_stats(&stats);
    if (stats.tx_packets == 0ULL || stats.rx_packets == 0ULL || stats.socket_count == 0ULL) {
        return -1;
    }
    if (net_diag_socket_close((uint32_t)sock) != 0) {
        return -1;
    }
    return 0;
}
