#include "net.h"
#include "priv.h"

static struct net32_desc net32_rx_ring[NET32_RING_CAP];
static struct net32_desc net32_tx_ring[NET32_RING_CAP];
static struct net32_socket net32_socks[NET32_SOCKET_CAP];
static uint32_t net32_rx_head = 0;
static uint32_t net32_tx_head = 0;
static uint32_t net32_rx_pkts = 0;
static uint32_t net32_tx_pkts = 0;
static uint32_t net32_link = 1;
static uint32_t net32_ipv4 = 0x0A00020FU;
static uint32_t net32_mac = 0x52540012U;
static uint32_t net32_sock_used = 0;
static uint32_t net32_last_status = NET32_STATUS_OK;
static uint32_t net32_pci_count = 0;
static uint32_t net32_ticks = 0;

static int net32_priv_ok(void) {
    if (priv32_ring() == PRIV32_RING3) {
        net32_last_status = NET32_STATUS_DENIED;
        return 0;
    }
    return 1;
}

void net32_init(void) {
    uint32_t i;
    for (i = 0; i < NET32_RING_CAP; i++) {
        net32_rx_ring[i].address = 0xC1000000U + i * NET32_FRAME_BYTES;
        net32_rx_ring[i].length = 0;
        net32_rx_ring[i].flags = 0;
        net32_rx_ring[i].owned = 0;
        net32_rx_ring[i].status = NET32_STATUS_OK;
        net32_tx_ring[i].address = 0xC2000000U + i * NET32_FRAME_BYTES;
        net32_tx_ring[i].length = 0;
        net32_tx_ring[i].flags = 0;
        net32_tx_ring[i].owned = 0;
        net32_tx_ring[i].status = NET32_STATUS_OK;
    }
    for (i = 0; i < NET32_SOCKET_CAP; i++) {
        net32_socks[i].used = 0;
        net32_socks[i].proto = NET32_SOCK_FREE;
        net32_socks[i].local_port = 0;
        net32_socks[i].remote_port = 0;
        net32_socks[i].remote_ip = 0;
        net32_socks[i].bytes = 0;
    }
    net32_rx_head = 0;
    net32_tx_head = 0;
    net32_rx_pkts = 0;
    net32_tx_pkts = 0;
    net32_link = 1;
    net32_ipv4 = 0x0A00020FU;
    net32_mac = 0x52540012U;
    net32_sock_used = 0;
    net32_last_status = NET32_STATUS_OK;
    net32_pci_count = 0;
    net32_ticks = 0;
}

uint32_t net32_rx_packets(void) {
    return net32_rx_pkts;
}

uint32_t net32_tx_packets(void) {
    return net32_tx_pkts;
}

uint32_t net32_link_up(void) {
    return net32_link;
}

uint32_t net32_ipv4_addr(void) {
    return net32_ipv4;
}

uint32_t net32_mac_lo(void) {
    return net32_mac;
}

uint32_t net32_socket_count(void) {
    return net32_sock_used;
}

uint32_t net32_ring_depth(void) {
    return NET32_RING_CAP;
}

uint32_t net32_status(void) {
    return net32_last_status;
}

uint32_t net32_pci_devices(void) {
    return net32_pci_count;
}

uint32_t net32_uptime_ticks(void) {
    return net32_ticks;
}

int net32_length_ok(uint16_t length) {
    return (length > 0U && length <= NET32_FRAME_BYTES) ? 1 : 0;
}

int net32_queue_rx(uint16_t length) {
    if (!net32_priv_ok()) {
        return -1;
    }
    if (!net32_length_ok(length)) {
        net32_last_status = NET32_STATUS_BADIDX;
        return -1;
    }
    if (net32_rx_head >= NET32_RING_CAP) {
        net32_rx_head = 0;
    }
    if (net32_rx_ring[net32_rx_head].owned) {
        net32_last_status = NET32_STATUS_FULL;
        return -1;
    }
    net32_rx_ring[net32_rx_head].length = length;
    net32_rx_ring[net32_rx_head].flags = 1U;
    net32_rx_ring[net32_rx_head].owned = 1U;
    net32_rx_ring[net32_rx_head].status = NET32_STATUS_OK;
    net32_rx_head = (net32_rx_head + 1U) % NET32_RING_CAP;
    net32_last_status = NET32_STATUS_OK;
    return 0;
}

int net32_queue_tx(uint16_t length) {
    if (!net32_priv_ok()) {
        return -1;
    }
    if (!net32_length_ok(length)) {
        net32_last_status = NET32_STATUS_BADIDX;
        return -1;
    }
    if (net32_tx_head >= NET32_RING_CAP) {
        net32_tx_head = 0;
    }
    if (net32_tx_ring[net32_tx_head].owned) {
        net32_last_status = NET32_STATUS_FULL;
        return -1;
    }
    net32_tx_ring[net32_tx_head].length = length;
    net32_tx_ring[net32_tx_head].flags = 1U;
    net32_tx_ring[net32_tx_head].owned = 1U;
    net32_tx_ring[net32_tx_head].status = NET32_STATUS_OK;
    net32_tx_head = (net32_tx_head + 1U) % NET32_RING_CAP;
    net32_last_status = NET32_STATUS_OK;
    return 0;
}

int net32_process(void) {
    uint32_t i;
    uint32_t done = 0;
    if (!net32_priv_ok()) {
        return -1;
    }
    for (i = 0; i < NET32_RING_CAP; i++) {
        if (net32_rx_ring[i].owned) {
            net32_rx_pkts = net32_rx_pkts + 1U;
            net32_rx_ring[i].owned = 0;
            done = done + 1U;
        }
        if (net32_tx_ring[i].owned) {
            net32_tx_pkts = net32_tx_pkts + 1U;
            net32_tx_ring[i].owned = 0;
            done = done + 1U;
        }
    }
    net32_last_status = NET32_STATUS_OK;
    return (int)done;
}

int net32_socket_open(uint8_t proto, uint16_t local_port, uint32_t remote_ip, uint16_t remote_port) {
    uint32_t i;
    if (!net32_priv_ok()) {
        return -1;
    }
    if (proto != NET32_SOCK_UDP && proto != NET32_SOCK_TCP) {
        net32_last_status = NET32_STATUS_BADIDX;
        return -1;
    }
    if (local_port == 0U) {
        net32_last_status = NET32_STATUS_BADIDX;
        return -1;
    }
    for (i = 0; i < NET32_SOCKET_CAP; i++) {
        if (!net32_socks[i].used) {
            net32_socks[i].used = 1;
            net32_socks[i].proto = proto;
            net32_socks[i].local_port = local_port;
            net32_socks[i].remote_port = remote_port;
            net32_socks[i].remote_ip = remote_ip;
            net32_socks[i].bytes = 0;
            net32_sock_used = net32_sock_used + 1U;
            net32_last_status = NET32_STATUS_OK;
            return (int)i;
        }
    }
    net32_last_status = NET32_STATUS_FULL;
    return -1;
}

int net32_socket_close(uint32_t index) {
    if (!net32_priv_ok()) {
        return -1;
    }
    if (index >= NET32_SOCKET_CAP || !net32_socks[index].used) {
        net32_last_status = NET32_STATUS_NOSOCK;
        return -1;
    }
    net32_socks[index].used = 0;
    net32_socks[index].proto = NET32_SOCK_FREE;
    net32_socks[index].local_port = 0;
    net32_socks[index].remote_port = 0;
    net32_socks[index].remote_ip = 0;
    net32_socks[index].bytes = 0;
    if (net32_sock_used > 0U) {
        net32_sock_used = net32_sock_used - 1U;
    }
    net32_last_status = NET32_STATUS_OK;
    return 0;
}

const struct net32_socket *net32_socket_get(uint32_t index) {
    if (index >= NET32_SOCKET_CAP) {
        return 0;
    }
    return &net32_socks[index];
}

int net32_bus_scan(void) {
    if (!net32_priv_ok()) {
        return -1;
    }
    net32_pci_count = 3U;
    net32_last_status = NET32_STATUS_OK;
    return 0;
}

int net32_tick(void) {
    net32_ticks = net32_ticks + 1U;
    net32_last_status = NET32_STATUS_OK;
    return 0;
}

int net32_self_test(void) {
    int sock;
    net32_init();
    if (net32_queue_rx(32U) != 0 || net32_queue_tx(32U) != 0) {
        return -1;
    }
    if (net32_process() < 2) {
        return -1;
    }
    sock = net32_socket_open(NET32_SOCK_UDP, 1234U, 0x0A000202U, 9U);
    if (sock < 0 || net32_socket_count() != 1U) {
        return -1;
    }
    if (net32_socket_close((uint32_t)sock) != 0 || net32_socket_count() != 0U) {
        return -1;
    }
    if (net32_bus_scan() != 0 || net32_pci_devices() == 0U) {
        return -1;
    }
    if (net32_tick() != 0 || net32_uptime_ticks() == 0U) {
        return -1;
    }
    if (net32_length_ok(0U) || !net32_length_ok(NET32_FRAME_BYTES) ||
        net32_length_ok((uint16_t)(NET32_FRAME_BYTES + 1U))) {
        return -1;
    }
    if (net32_socket_open(NET32_SOCK_UDP, 0U, 0U, 0U) >= 0) {
        return -1;
    }
    return 0;
}
