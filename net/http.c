#include "internal.h"

int find_header_end(const char *buf, size_t len, size_t *out_pos) {
    for (size_t i = 0; i + 3U < len; i++) {
        if (buf[i] == '\r' && buf[i + 1U] == '\n' && buf[i + 2U] == '\r' && buf[i + 3U] == '\n') {
            *out_pos = i + 4U;
            return 0;
        }
    }
    return -1;
}

int parse_content_length(const char *buf, size_t header_len, size_t *out_len, int *found) {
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

int response_complete(void) {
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
