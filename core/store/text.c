#include "internal.h"
#include "../shell.h"
#include "../../net/net.h"
#include "../../drivers/console/console.h"
#include "../auth.h"

void set_error(const char *text) {
    size_t i = 0;
    if (text == 0) {
        last_error[0] = '\0';
        return;
    }
    while (text[i] != '\0' && i + 1U < sizeof(last_error)) {
        last_error[i] = text[i];
        i++;
    }
    last_error[i] = '\0';
}

const char *store_last_error(void) {
    const char *text;
    spinlock_acquire(&store_lock);
    text = last_error;
    spinlock_release(&store_lock);
    return text;
}

size_t text_len(const char *s) {
    size_t n = 0;
    while (s[n] != '\0') {
        n++;
    }
    return n;
}

int text_equal(const char *a, const char *b) {
    if (a == 0 || b == 0) {
        return a == b ? 1 : 0;
    }
    while (*a != '\0' && *b != '\0') {
        if (*a != *b) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

void copy_text(char *dst, const char *src, size_t cap) {
    if (cap == 0 || dst == 0) {
        return;
    }
    if (src == 0) {
        dst[0] = '\0';
        return;
    }
    size_t i = 0;
    while (i + 1U < cap && src[i] != '\0') {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

int name_ok(const char *name) {
    if (name == 0 || name[0] == '\0' || text_len(name) >= STORE_NAME_MAX) {
        return 0;
    }
    for (size_t i = 0; name[i] != '\0'; i++) {
        char c = name[i];
        int ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                 (c >= '0' && c <= '9') || c == '_' || c == '-';
        if (!ok) {
            return 0;
        }
    }
    return 1;
}

int parse_uint(const char *s, unsigned int *out) {
    if (s == 0 || *s == '\0') {
        return -1;
    }
    unsigned int value = 0;
    while (*s != '\0') {
        if (*s < '0' || *s > '9') {
            return -1;
        }
        value = (value * 10U) + (unsigned int)(*s - '0');
        s++;
    }
    *out = value;
    return 0;
}

void append_text(char *dst, size_t cap, size_t *pos, const char *src) {
    for (size_t i = 0; src[i] != '\0' && *pos + 1U < cap; i++) {
        dst[(*pos)++] = src[i];
    }
    dst[*pos] = '\0';
}

void append_uint(char *dst, size_t cap, size_t *pos, unsigned int value) {
    char tmp[12];
    size_t n = 0;
    if (value == 0) {
        tmp[n++] = '0';
    } else {
        char rev[12];
        size_t r = 0;
        while (value > 0 && r < sizeof(rev)) {
            rev[r++] = (char)('0' + (value % 10U));
            value /= 10U;
        }
        while (r > 0) {
            tmp[n++] = rev[--r];
        }
    }
    tmp[n] = '\0';
    append_text(dst, cap, pos, tmp);
}

void package_path(const char *name, char *out, size_t cap) {
    size_t pos = 0;
    append_text(out, cap, &pos, "/pkg.");
    append_text(out, cap, &pos, name);
}

void sidecar_path(const char *name, const char *suffix, char *out, size_t cap) {
    size_t pos = 0;
    append_text(out, cap, &pos, "/pkg.");
    append_text(out, cap, &pos, name);
    append_text(out, cap, &pos, suffix);
}
