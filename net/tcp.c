#include "internal.h"

int tcp_wait_flag(int *flag, uint32_t attempts) {
    for (uint32_t attempt = 0; attempt < attempts; attempt++) {
        net_pause();
        if (*flag || tcp_reset) {
            return tcp_reset ? -1 : 0;
        }
    }
    return -1;
}

int tcp_connect(const uint8_t ip[4], uint16_t port) {
    if (resolve_route(ip) != 0) {
        return -1;
    }
    copy_bytes(tcp_remote_ip, ip, 4);
    tcp_remote_port = port;
    tcp_local_port = next_port++;
    if (next_port < 49152U) {
        next_port = 49152U;
    }
    tcp_local_seq = 1000U + (uint32_t)pit_get_ticks();
    tcp_remote_seq = 0;
    tcp_rx_len = 0;
    tcp_connected = 0;
    tcp_syn_acked = 0;
    tcp_peer_fin = 0;
    tcp_reset = 0;
    tcp_acked_seq = 0;

    for (int attempt = 0; attempt < 4; attempt++) {
        send_tcp(TCP_SYN, 0, 0, tcp_local_seq);
        if (tcp_wait_flag(&tcp_syn_acked, 250U) == 0) {
            tcp_local_seq += 1U;
            return 0;
        }
        if (tcp_reset) {
            return -1;
        }
    }
    return -1;
}

int tcp_send_data(const uint8_t *data, size_t len) {
    uint32_t expect = tcp_local_seq + (uint32_t)len;
    for (int attempt = 0; attempt < 5; attempt++) {
        if (send_tcp((uint8_t)(TCP_PSH | TCP_ACK), data, len, tcp_local_seq) != 0) {
            return -1;
        }
        for (uint32_t attempt = 0; attempt < 200U; attempt++) {
            net_pause();
            if (tcp_reset) {
                return -1;
            }
            if (tcp_acked_seq == expect || (int32_t)(tcp_acked_seq - expect) >= 0) {
                tcp_local_seq = expect;
                return 0;
            }
        }
    }
    return -1;
}

void tcp_close(void) {
    if (!tcp_connected && !tcp_peer_fin) {
        return;
    }
    send_tcp((uint8_t)(TCP_FIN | TCP_ACK), 0, 0, tcp_local_seq);
    tcp_local_seq += 1U;
    for (uint32_t attempt = 0; attempt < 80U; attempt++) {
        net_pause();
        if (tcp_peer_fin) {
            break;
        }
    }
    tcp_connected = 0;
}
