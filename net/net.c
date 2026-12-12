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

static uint8_t local_mac[6];
static uint8_t local_ip[4] = {10, 0, 2, 15};
static uint8_t local_mask[4] = {255, 255, 255, 0};
static uint8_t gateway_ip[4] = {10, 0, 2, 2};
static struct arp_entry arp_table[NET_ARP_MAX];
static uint16_t ip_ident = 1;
static uint16_t next_port = 49152;
static int network_ready = 0;

static uint8_t tcp_rx[TCP_RX_MAX];
static size_t tcp_rx_len = 0;
static uint32_t tcp_local_seq = 0;
static uint32_t tcp_remote_seq = 0;
static uint16_t tcp_local_port = 0;
static uint16_t tcp_remote_port = 0;
static uint8_t tcp_remote_ip[4];
static int tcp_connected = 0;
static int tcp_syn_acked = 0;
static int tcp_peer_fin = 0;
static int tcp_reset = 0;
static uint32_t tcp_acked_seq = 0;
static int ping_reply = 0;
static uint16_t ping_ident = 0x4B52U;
static uint16_t ping_seq = 1;

static uint16_t read_be16(const uint8_t *p) {
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static uint32_t read_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static void write_be16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)(v & 0xFFU);
}

static void write_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)((v >> 16) & 0xFFU);
    p[2] = (uint8_t)((v >> 8) & 0xFFU);
    p[3] = (uint8_t)(v & 0xFFU);
}

static void copy_bytes(void *dst, const void *src, size_t len) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    for (size_t i = 0; i < len; i++) {
        d[i] = s[i];
    }
}

static int bytes_equal(const uint8_t *a, const uint8_t *b, size_t len) {
    for (size_t i = 0; i < len; i++) {
        if (a[i] != b[i]) {
            return 0;
        }
    }
    return 1;
}

static uint16_t checksum_finish(uint32_t sum) {
    while (sum >> 16) {
        sum = (sum & 0xFFFFU) + (sum >> 16);
    }
    return (uint16_t)~sum;
}

static uint32_t checksum_add(uint32_t sum, const uint8_t *data, size_t len) {
    while (len > 1U) {
        sum += ((uint32_t)data[0] << 8) | data[1];
        data += 2;
        len -= 2U;
    }
    if (len != 0U) {
        sum += (uint32_t)data[0] << 8;
    }
    return sum;
}

static uint16_t ipv4_checksum(const uint8_t *header, size_t len) {
    return checksum_finish(checksum_add(0, header, len));
}

static uint16_t transport_checksum(const uint8_t src[4], const uint8_t dst[4], uint8_t proto, const uint8_t *seg, size_t len) {
    uint32_t sum = 0;
    sum = checksum_add(sum, src, 4);
    sum = checksum_add(sum, dst, 4);
    sum += proto;
    sum += (uint32_t)len;
    sum = checksum_add(sum, seg, len);
    uint16_t result = checksum_finish(sum);
    if (proto == IP_PROTO_UDP && result == 0) {
        return 0xFFFFU;
    }
    return result;
}

static void arp_store(const uint8_t ip[4], const uint8_t mac[6]) {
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

static int arp_lookup(const uint8_t ip[4], uint8_t mac[6]) {
    for (size_t i = 0; i < NET_ARP_MAX; i++) {
        if (arp_table[i].used && bytes_equal(arp_table[i].ip, ip, 4)) {
            copy_bytes(mac, arp_table[i].mac, 6);
            return 0;
        }
    }
    return -1;
}

static int send_frame(const uint8_t dst_mac[6], uint16_t eth_type, const uint8_t *payload, size_t len) {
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

static int send_arp(uint16_t oper, const uint8_t target_mac[6], const uint8_t target_ip[4], const uint8_t dst_mac[6]) {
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

static void next_hop_ip(const uint8_t dst[4], uint8_t hop[4]) {
    int local = 1;
    for (int i = 0; i < 4; i++) {
        if ((dst[i] & local_mask[i]) != (local_ip[i] & local_mask[i])) {
            local = 0;
        }
    }
    copy_bytes(hop, local ? dst : gateway_ip, 4);
}

static int send_ipv4(const uint8_t dst_ip[4], uint8_t proto, const uint8_t *payload, size_t len) {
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

static int send_tcp(uint8_t flags, const uint8_t *data, size_t len, uint32_t seq) {
    uint8_t seg[NET_FRAME_MAX];
    if (len + 20U > sizeof(seg)) {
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

static void handle_arp(const uint8_t *pkt, size_t len) {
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

static void handle_icmp(const uint8_t *src_ip, const uint8_t *pkt, size_t len) {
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

static void handle_tcp(const uint8_t *src_ip, const uint8_t *pkt, size_t len) {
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
    uint8_t header_len = (uint8_t)((pkt[12] >> 4) * 4U);
    uint8_t flags = pkt[13];
    if (header_len < 20U || header_len > len) {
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

static void handle_ipv4(const uint8_t *pkt, size_t len) {
    if (len < 20U) {
        return;
    }
    uint8_t ihl = (uint8_t)((pkt[0] & 0x0FU) * 4U);
    if (ihl < 20U || ihl > len) {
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

static void net_poll(void) {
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

static void net_pause(void) {
    net_poll();
    for (volatile uint32_t i = 0; i < 40000U; i++) {
    }
}

static int arp_resolve(const uint8_t ip[4]) {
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

static int resolve_route(const uint8_t dst[4]) {
    uint8_t hop[4];
    next_hop_ip(dst, hop);
    return arp_resolve(hop);
}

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
    if (len + 8U > sizeof(pkt)) {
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

static int tcp_wait_flag(int *flag, uint32_t attempts) {
    for (uint32_t attempt = 0; attempt < attempts; attempt++) {
        net_pause();
        if (*flag || tcp_reset) {
            return tcp_reset ? -1 : 0;
        }
    }
    return -1;
}

static int tcp_connect(const uint8_t ip[4], uint16_t port) {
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

static int tcp_send_data(const uint8_t *data, size_t len) {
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

static void tcp_close(void) {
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

static int find_header_end(const char *buf, size_t len, size_t *out_pos) {
    for (size_t i = 0; i + 3U < len; i++) {
        if (buf[i] == '\r' && buf[i + 1U] == '\n' && buf[i + 2U] == '\r' && buf[i + 3U] == '\n') {
            *out_pos = i + 4U;
            return 0;
        }
    }
    return -1;
}

static int parse_content_length(const char *buf, size_t header_len, size_t *out_len, int *found) {
    *found = 0;
    *out_len = 0;
    const char *key = "Content-Length:";
    for (size_t i = 0; i + 15U < header_len; i++) {
        size_t k = 0;
        while (key[k] != '\0') {
            char a = buf[i + k];
            char b = key[k];
            if (a >= 'A' && a <= 'Z') {
                a = (char)(a + 32);
            }
            if (b >= 'A' && b <= 'Z') {
                b = (char)(b + 32);
            }
            if (a != b) {
                break;
            }
            k++;
        }
        if (key[k] == '\0') {
            size_t p = i + k;
            while (p < header_len && (buf[p] == ' ' || buf[p] == '\t')) {
                p++;
            }
            size_t value = 0;
            while (p < header_len && buf[p] >= '0' && buf[p] <= '9') {
                value = (value * 10U) + (size_t)(buf[p] - '0');
                p++;
            }
            *out_len = value;
            *found = 1;
            return 0;
        }
    }
    return 0;
}

static int response_complete(void) {
    size_t header_end = 0;
    if (find_header_end((const char *)tcp_rx, tcp_rx_len, &header_end) != 0) {
        return 0;
    }
    size_t content_len = 0;
    int found = 0;
    parse_content_length((const char *)tcp_rx, header_end, &content_len, &found);
    if (found) {
        return tcp_rx_len >= header_end + content_len;
    }
    return tcp_peer_fin;
}

int net_http_get(const uint8_t ip[4], uint16_t port, const char *path, char *out, size_t cap, size_t *out_len, int *out_status) {
    if (!net_ready() || path == 0 || out == 0 || cap == 0) {
        return -1;
    }
    if (tcp_connect(ip, port) != 0) {
        return -1;
    }

    char req[256];
    size_t pos = 0;
    const char *prefix = "GET ";
    const char *suffix = " HTTP/1.0\r\nHost: store\r\nConnection: close\r\n\r\n";
    for (size_t i = 0; prefix[i] != '\0' && pos + 1U < sizeof(req); i++) {
        req[pos++] = prefix[i];
    }
    for (size_t i = 0; path[i] != '\0' && pos + 1U < sizeof(req); i++) {
        req[pos++] = path[i];
    }
    for (size_t i = 0; suffix[i] != '\0' && pos + 1U < sizeof(req); i++) {
        req[pos++] = suffix[i];
    }
    req[pos] = '\0';

    if (tcp_send_data((const uint8_t *)req, pos) != 0) {
        tcp_close();
        return -1;
    }

    for (uint32_t attempt = 0; attempt < 800U; attempt++) {
        net_pause();
        if (tcp_reset) {
            tcp_close();
            return -1;
        }
        if (response_complete()) {
            break;
        }
        if (tcp_peer_fin && tcp_rx_len > 0) {
            break;
        }
    }
    tcp_close();

    if (tcp_rx_len < 12U) {
        return -1;
    }
    int status = 0;
    if (tcp_rx[0] == 'H' && tcp_rx[1] == 'T' && tcp_rx[2] == 'T' && tcp_rx[3] == 'P') {
        size_t i = 0;
        while (i < tcp_rx_len && tcp_rx[i] != ' ') {
            i++;
        }
        while (i < tcp_rx_len && tcp_rx[i] == ' ') {
            i++;
        }
        while (i < tcp_rx_len && tcp_rx[i] >= '0' && tcp_rx[i] <= '9') {
            status = (status * 10) + (tcp_rx[i] - '0');
            i++;
        }
    }
    if (out_status != 0) {
        *out_status = status;
    }

    size_t header_end = 0;
    if (find_header_end((const char *)tcp_rx, tcp_rx_len, &header_end) != 0) {
        return -1;
    }
    size_t body_len = tcp_rx_len - header_end;
    size_t content_len = 0;
    int found = 0;
    parse_content_length((const char *)tcp_rx, header_end, &content_len, &found);
    if (found && content_len < body_len) {
        body_len = content_len;
    }
    if (body_len + 1U > cap) {
        body_len = cap - 1U;
    }
    for (size_t i = 0; i < body_len; i++) {
        out[i] = (char)tcp_rx[header_end + i];
    }
    out[body_len] = '\0';
    if (out_len != 0) {
        *out_len = body_len;
    }
    return (status == 200) ? 0 : -1;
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
