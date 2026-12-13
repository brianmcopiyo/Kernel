#include "internal.h"

int send_tcp(uint8_t flags, const uint8_t *data, size_t len, uint32_t seq) {
    uint8_t seg[NET_FRAME_MAX];
    if (len > sizeof(seg) - 20U) {
        return -1;
    }
    if (len > 0 && data == 0) {
        return -1;
    }
    write_be16(seg + 0, tcp_local_port);
    write_be16(seg + 2, tcp_remote_port);
    write_be32(seg + 4, seq);
    write_be32(seg + 8, tcp_remote_seq);
    seg[12] = 0x50;
    seg[13] = flags;
    write_be16(seg + 14, 4096);
    write_be16(seg + 16, 0);
    write_be16(seg + 18, 0);
    if (len > 0) {
        copy_bytes(seg + 20, data, len);
    }
    write_be16(seg + 16, transport_checksum(local_ip, tcp_remote_ip, IP_PROTO_TCP, seg, 20U + len));
    return send_ipv4(tcp_remote_ip, IP_PROTO_TCP, seg, 20U + len);
}

void handle_arp(const uint8_t *pkt, size_t len) {
    if (len < 28U) {
        return;
    }
    uint16_t oper = read_be16(pkt + 6);
    const uint8_t *sender_mac = pkt + 8;
    const uint8_t *sender_ip = pkt + 14;
    const uint8_t *target_ip = pkt + 24;
    arp_store(sender_ip, sender_mac);
    if (oper == ARP_REQUEST && bytes_equal(target_ip, local_ip, 4)) {
        send_arp(ARP_REPLY, sender_mac, sender_ip, sender_mac);
    }
}

void handle_icmp(const uint8_t *src_ip, const uint8_t *pkt, size_t len) {
    if (len < 8U) {
        return;
    }
    if (pkt[0] == 0 && read_be16(pkt + 4) == ping_ident) {
        ping_reply = 1;
        return;
    }
    if (pkt[0] != 8) {
        return;
    }
    uint8_t reply[NET_FRAME_MAX];
    if (len > sizeof(reply)) {
        return;
    }
    copy_bytes(reply, pkt, len);
    reply[0] = 0;
    write_be16(reply + 2, 0);
    write_be16(reply + 2, ipv4_checksum(reply, len));
    send_ipv4(src_ip, IP_PROTO_ICMP, reply, len);
}

void handle_tcp(const uint8_t *src_ip, const uint8_t *pkt, size_t len) {
    if (len < 20U || !bytes_equal(src_ip, tcp_remote_ip, 4)) {
        return;
    }
    uint16_t src_port = read_be16(pkt + 0);
    uint16_t dst_port = read_be16(pkt + 2);
    if (src_port != tcp_remote_port || dst_port != tcp_local_port) {
        return;
    }
    uint32_t seq = read_be32(pkt + 4);
    uint32_t ack = read_be32(pkt + 8);
    uint16_t header_len = (uint16_t)((pkt[12] >> 4) * 4U);
    uint8_t flags = pkt[13];
    if (header_len < 20U || (size_t)header_len > len) {
        return;
    }
    if ((flags & TCP_RST) != 0) {
        tcp_reset = 1;
        tcp_connected = 0;
        return;
    }
    if ((flags & TCP_ACK) != 0) {
        tcp_acked_seq = ack;
    }
    if ((flags & TCP_SYN) != 0 && (flags & TCP_ACK) != 0) {
        tcp_remote_seq = seq + 1U;
        tcp_syn_acked = 1;
        tcp_connected = 1;
        send_tcp(TCP_ACK, 0, 0, tcp_local_seq);
        return;
    }
    size_t payload_len = len - header_len;
    if (payload_len > 0 && seq == tcp_remote_seq) {
        if (tcp_rx_len + payload_len > sizeof(tcp_rx)) {
            payload_len = sizeof(tcp_rx) - tcp_rx_len;
        }
        copy_bytes(tcp_rx + tcp_rx_len, pkt + header_len, payload_len);
        tcp_rx_len += payload_len;
        tcp_remote_seq += (uint32_t)payload_len;
        send_tcp(TCP_ACK, 0, 0, tcp_local_seq);
    }
    if ((flags & TCP_FIN) != 0) {
        if (seq == tcp_remote_seq || seq + (uint32_t)payload_len == tcp_remote_seq) {
            tcp_remote_seq += 1U;
        }
        tcp_peer_fin = 1;
        send_tcp(TCP_ACK, 0, 0, tcp_local_seq);
    }
}

void handle_ipv4(const uint8_t *pkt, size_t len) {
    if (len < 20U) {
        return;
    }
    uint16_t ihl = (uint16_t)((pkt[0] & 0x0FU) * 4U);
    if (ihl < 20U || (size_t)ihl > len) {
        return;
    }
    if (!bytes_equal(pkt + 16, local_ip, 4)) {
        return;
    }
    uint16_t total = read_be16(pkt + 2);
    if (total > len) {
        total = (uint16_t)len;
    }
    if (total < ihl) {
        return;
    }
    const uint8_t *payload = pkt + ihl;
    size_t payload_len = (size_t)total - ihl;
    if (pkt[9] == IP_PROTO_ICMP) {
        handle_icmp(pkt + 12, payload, payload_len);
    } else if (pkt[9] == IP_PROTO_TCP) {
        handle_tcp(pkt + 12, payload, payload_len);
    }
}

void net_poll(void) {
    uint8_t frame[NET_FRAME_MAX];
    size_t len = 0;
    while (e1000_recv(frame, sizeof(frame), &len) == 0) {
        if (len < 14U) {
            continue;
        }
        net_diag_note_rx(len);
        uint16_t type = read_be16(frame + 12);
        if (type == ETH_TYPE_ARP) {
            handle_arp(frame + 14, len - 14U);
        } else if (type == ETH_TYPE_IPV4) {
            handle_ipv4(frame + 14, len - 14U);
        }
    }
}

void net_pause(void) {
    net_poll();
    for (volatile uint32_t i = 0; i < 40000U; i++) {
    }
}

int arp_resolve(const uint8_t ip[4]) {
    uint8_t mac[6];
    if (arp_lookup(ip, mac) == 0) {
        return 0;
    }
    uint8_t broadcast[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    uint8_t zero[6] = {0, 0, 0, 0, 0, 0};
    for (uint32_t attempt = 0; attempt < 400U; attempt++) {
        if ((attempt % 40U) == 0U) {
            send_arp(ARP_REQUEST, zero, ip, broadcast);
        }
        net_pause();
        if (arp_lookup(ip, mac) == 0) {
            return 0;
        }
    }
    return -1;
}

int resolve_route(const uint8_t dst[4]) {
    uint8_t hop[4];
    next_hop_ip(dst, hop);
    return arp_resolve(hop);
}
