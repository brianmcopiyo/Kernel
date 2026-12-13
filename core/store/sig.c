#include "internal.h"
#include "../shell.h"
#include "../../net/net.h"
#include "../../drivers/console/console.h"
#include "../auth.h"

uint32_t fnv_feed(uint32_t hash, const uint8_t *data, size_t len) {
    for (size_t i = 0; i < len; i++) {
        hash ^= data[i];
        hash *= 16777619U;
    }
    return hash;
}

uint32_t package_signature(const char *name, const char *version, const char *payload, size_t len,
                                  const char *path, const char *allow) {
    uint32_t hash = 2166136261U;
    const char *key = "store-key";
    hash = fnv_feed(hash, (const uint8_t *)key, text_len(key));
    hash = fnv_feed(hash, (const uint8_t *)name, text_len(name));
    hash = fnv_feed(hash, (const uint8_t *)version, text_len(version));
    hash = fnv_feed(hash, (const uint8_t *)payload, len);
    if (path != 0 && path[0] != '\0') {
        hash = fnv_feed(hash, (const uint8_t *)path, text_len(path));
    }
    if (allow != 0 && allow[0] != '\0') {
        hash = fnv_feed(hash, (const uint8_t *)allow, text_len(allow));
    }
    return hash;
}

void format_hex8(uint32_t value, char *out) {
    static const char hex[] = "0123456789abcdef";
    for (int i = 7; i >= 0; i--) {
        out[i] = hex[value & 0xFU];
        value >>= 4;
    }
    out[8] = '\0';
}

int hex_equal(const char *a, const char *b) {
    for (size_t i = 0; i < 8U; i++) {
        char ca = a[i];
        char cb = b[i];
        if (ca >= 'A' && ca <= 'F') {
            ca = (char)(ca + 32);
        }
        if (cb >= 'A' && cb <= 'F') {
            cb = (char)(cb + 32);
        }
        if (ca != cb || ca == '\0') {
            return 0;
        }
    }
    return 1;
}
