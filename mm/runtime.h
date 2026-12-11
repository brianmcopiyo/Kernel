#ifndef MM_RUNTIME_H
#define MM_RUNTIME_H

#include <stddef.h>
#include <stdint.h>

void *memcpy(void *dst, const void *src, size_t n);
void *memset(void *dst, int value, size_t n);
void *memmove(void *dst, const void *src, size_t n);
int memcmp(const void *left, const void *right, size_t n);
void runtime_enable_fpu(void);

#endif
