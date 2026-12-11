#include <stddef.h>
#include <stdint.h>

void *memcpy(void *dst, const void *src, size_t n) {
    uint8_t *out = (uint8_t *)dst;
    const uint8_t *in = (const uint8_t *)src;
    for (size_t i = 0; i < n; i++) {
        out[i] = in[i];
    }
    return dst;
}

void *memset(void *dst, int value, size_t n) {
    uint8_t *out = (uint8_t *)dst;
    uint8_t byte = (uint8_t)value;
    for (size_t i = 0; i < n; i++) {
        out[i] = byte;
    }
    return dst;
}

void *memmove(void *dst, const void *src, size_t n) {
    uint8_t *out = (uint8_t *)dst;
    const uint8_t *in = (const uint8_t *)src;
    if (out == in || n == 0) {
        return dst;
    }
    if (out < in) {
        for (size_t i = 0; i < n; i++) {
            out[i] = in[i];
        }
    } else {
        for (size_t i = n; i > 0; i--) {
            out[i - 1] = in[i - 1];
        }
    }
    return dst;
}

int memcmp(const void *left, const void *right, size_t n) {
    const uint8_t *a = (const uint8_t *)left;
    const uint8_t *b = (const uint8_t *)right;
    for (size_t i = 0; i < n; i++) {
        if (a[i] != b[i]) {
            return (int)a[i] - (int)b[i];
        }
    }
    return 0;
}
