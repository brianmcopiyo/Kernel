#include "vfs_internal.h"

int rle_compress(const uint8_t *src, size_t len, uint8_t *dst, size_t dst_max, size_t *out_len) {
    size_t in = 0;
    size_t out = 0;

    while (in < len) {
        uint8_t value = src[in];
        size_t run = 1;
        while (in + run < len && src[in + run] == value && run < VFS_RLE_MAX_RUN) {
            run++;
        }

        if (run >= 3U || value == VFS_RLE_MARKER) {
            if (out + 3U > dst_max) {
                return -1;
            }
            dst[out++] = (uint8_t)VFS_RLE_MARKER;
            dst[out++] = (uint8_t)run;
            dst[out++] = value;
            in += run;
        } else {
            for (size_t i = 0; i < run; i++) {
                if (out + 1U > dst_max) {
                    return -1;
                }
                dst[out++] = value;
            }
            in += run;
        }
    }

    if (out_len != 0) {
        *out_len = out;
    }
    return 0;
}

int rle_decompress(const uint8_t *src, size_t len, uint8_t *dst, size_t dst_max, size_t *out_len) {
    size_t in = 0;
    size_t out = 0;

    while (in < len) {
        uint8_t value = src[in++];
        if (value != (uint8_t)VFS_RLE_MARKER) {
            if (out + 1U > dst_max) {
                return -1;
            }
            dst[out++] = value;
            continue;
        }

        if (in >= len) {
            return -1;
        }
        uint8_t count = src[in++];
        if (count == 0) {
            if (out + 1U > dst_max) {
                return -1;
            }
            dst[out++] = (uint8_t)VFS_RLE_MARKER;
            continue;
        }
        if (in >= len) {
            return -1;
        }
        uint8_t repeated = src[in++];
        if (out + (size_t)count > dst_max) {
            return -1;
        }
        for (uint8_t i = 0; i < count; i++) {
            dst[out++] = repeated;
        }
    }

    if (out_len != 0) {
        *out_len = out;
    }
    return 0;
}
