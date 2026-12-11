#include "runtime.h"

void runtime_enable_fpu(void) {
    uint64_t cr0;
    uint64_t cr4;
    __asm__ volatile("mov %%cr0, %0" : "=r"(cr0));
    cr0 &= ~(1ULL << 2);
    cr0 |= (1ULL << 1);
    cr0 &= ~(1ULL << 3);
    __asm__ volatile("mov %0, %%cr0" : : "r"(cr0) : "memory");
    __asm__ volatile("mov %%cr4, %0" : "=r"(cr4));
    cr4 |= (1ULL << 9);
    cr4 |= (1ULL << 10);
    __asm__ volatile("mov %0, %%cr4" : : "r"(cr4) : "memory");
    __asm__ volatile("fninit");
}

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
