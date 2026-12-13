#include "internal.h"

void arp_store(const uint8_t ip[4], const uint8_t mac[6]) {
    for (size_t i = 0; i < NET_ARP_MAX; i++) {
        if (arp_table[i].used && bytes_equal(arp_table[i].ip, ip, 4)) {
            copy_bytes(arp_table[i].mac, mac, 6);
            return;
        }
    }
    for (size_t i = 0; i < NET_ARP_MAX; i++) {
        if (!arp_table[i].used) {
            copy_bytes(arp_table[i].ip, ip, 4);
            copy_bytes(arp_table[i].mac, mac, 6);
            arp_table[i].used = 1;
            net_diag_note_arp();
            return;
        }
    }
    copy_bytes(arp_table[0].ip, ip, 4);
    copy_bytes(arp_table[0].mac, mac, 6);
    arp_table[0].used = 1;
    net_diag_note_arp();
}

int arp_lookup(const uint8_t ip[4], uint8_t mac[6]) {
    for (size_t i = 0; i < NET_ARP_MAX; i++) {
        if (arp_table[i].used && bytes_equal(arp_table[i].ip, ip, 4)) {
            copy_bytes(mac, arp_table[i].mac, 6);
            return 0;
        }
    }
    return -1;
}

int send_frame(const uint8_t dst_mac[6], uint16_t eth_type, const uint8_t *payload, size_t len) {
    uint8_t frame[NET_FRAME_MAX];
    if (len + 14U > sizeof(frame)) {
        return -1;
    }
    copy_bytes(frame, dst_mac, 6);
    copy_bytes(frame + 6, local_mac, 6);
    write_be16(frame + 12, eth_type);
    copy_bytes(frame + 14, payload, len);
    if (e1000_send(frame, len + 14U) != 0) {
        return -1;
    }
    net_diag_note_tx(len + 14U);
    return 0;
}

int send_arp(uint16_t oper, const uint8_t target_mac[6], const uint8_t target_ip[4], const uint8_t dst_mac[6]) {
    uint8_t pkt[28];
    write_be16(pkt + 0, 1);
    write_be16(pkt + 2, ETH_TYPE_IPV4);
    pkt[4] = 6;
    pkt[5] = 4;
    write_be16(pkt + 6, oper);
    copy_bytes(pkt + 8, local_mac, 6);
    copy_bytes(pkt + 14, local_ip, 4);
    copy_bytes(pkt + 18, target_mac, 6);
    copy_bytes(pkt + 24, target_ip, 4);
    return send_frame(dst_mac, ETH_TYPE_ARP, pkt, sizeof(pkt));
}

void next_hop_ip(const uint8_t dst[4], uint8_t hop[4]) {
    int local = 1;
    for (int i = 0; i < 4; i++) {
        if ((dst[i] & local_mask[i]) != (local_ip[i] & local_mask[i])) {
            local = 0;
        }
    }
    copy_bytes(hop, local ? dst : gateway_ip, 4);
}

int send_ipv4(const uint8_t dst_ip[4], uint8_t proto, const uint8_t *payload, size_t len) {
    uint8_t hop[4];
    uint8_t mac[6];
    next_hop_ip(dst_ip, hop);
    if (arp_lookup(hop, mac) != 0) {
        return -1;
    }
    uint8_t pkt[NET_FRAME_MAX];
    if (len + 20U > sizeof(pkt)) {
        return -1;
    }
    pkt[0] = 0x45;
    pkt[1] = 0;
    write_be16(pkt + 2, (uint16_t)(20U + len));
    write_be16(pkt + 4, ip_ident++);
    write_be16(pkt + 6, 0x4000U);
    pkt[8] = 64;
    pkt[9] = proto;
    write_be16(pkt + 10, 0);
    copy_bytes(pkt + 12, local_ip, 4);
    copy_bytes(pkt + 16, dst_ip, 4);
    write_be16(pkt + 10, ipv4_checksum(pkt, 20));
    copy_bytes(pkt + 20, payload, len);
    return send_frame(mac, ETH_TYPE_IPV4, pkt, 20U + len);
}
