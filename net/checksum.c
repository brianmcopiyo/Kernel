#include "internal.h"

uint16_t read_be16(const uint8_t *p) {
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

uint32_t read_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

void write_be16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)(v & 0xFFU);
}

void write_be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)((v >> 16) & 0xFFU);
    p[2] = (uint8_t)((v >> 8) & 0xFFU);
    p[3] = (uint8_t)(v & 0xFFU);
}

void copy_bytes(void *dst, const void *src, size_t len) {
    uint8_t *d = (uint8_t *)dst;
    const uint8_t *s = (const uint8_t *)src;
    for (size_t i = 0; i < len; i++) {
        d[i] = s[i];
    }
}

int bytes_equal(const uint8_t *a, const uint8_t *b, size_t len) {
    for (size_t i = 0; i < len; i++) {
        if (a[i] != b[i]) {
            return 0;
        }
    }
    return 1;
}

uint16_t checksum_finish(uint32_t sum) {
    while (sum >> 16) {
        sum = (sum & 0xFFFFU) + (sum >> 16);
    }
    return (uint16_t)~sum;
}

uint32_t checksum_add(uint32_t sum, const uint8_t *data, size_t len) {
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

uint16_t ipv4_checksum(const uint8_t *header, size_t len) {
    return checksum_finish(checksum_add(0, header, len));
}

uint16_t transport_checksum(const uint8_t src[4], const uint8_t dst[4], uint8_t proto, const uint8_t *seg, size_t len) {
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
