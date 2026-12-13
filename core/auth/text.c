#include "db.h"
#include "../shell.h"
#include "../store.h"
#include "../../fs/vfs.h"

size_t auth_text_length(const char *s) {
    size_t n = 0;
    while (s != 0 && s[n] != '\0') {
        n++;
    }
    return n;
}

int auth_text_equal(const char *a, const char *b) {
    if (a == 0 || b == 0) {
        return 0;
    }
    size_t i = 0;
    while (a[i] != '\0' && b[i] != '\0') {
        if (a[i] != b[i]) {
            return 0;
        }
        i++;
    }
    return a[i] == b[i];
}

int auth_text_starts(const char *s, const char *prefix) {
    if (s == 0 || prefix == 0) {
        return 0;
    }
    size_t i = 0;
    while (prefix[i] != '\0') {
        if (s[i] != prefix[i]) {
            return 0;
        }
        i++;
    }
    return 1;
}

void auth_text_copy(char *dst, size_t cap, const char *src) {
    if (dst == 0 || cap == 0) {
        return;
    }
    size_t i = 0;
    if (src != 0) {
        while (i + 1U < cap && src[i] != '\0') {
            dst[i] = src[i];
            i++;
        }
    }
    dst[i] = '\0';
}

void auth_text_append(char *dst, size_t cap, const char *src) {
    size_t cur = auth_text_length(dst);
    if (cur + 1U >= cap || src == 0) {
        return;
    }
    size_t i = 0;
    while (cur + i + 1U < cap && src[i] != '\0') {
        dst[cur + i] = src[i];
        i++;
    }
    dst[cur + i] = '\0';
}

char auth_ascii_lower(char c) {
    if (c >= 'A' && c <= 'Z') {
        return (char)(c + ('a' - 'A'));
    }
    return c;
}

int auth_database_path(const char *norm) {
    return auth_text_equal(norm, "/etc/users.db") ||
           auth_text_equal(norm, "/etc/perms.db") ||
           auth_text_equal(norm, "/apps/registry.db") ||
           auth_text_equal(norm, "/packages.db") ||
           auth_text_equal(norm, "/store/system.next") ||
           auth_text_equal(norm, "/store/staging/kernel.elf") ||
           auth_text_equal(norm, "/store/registry.db") ||
           auth_text_equal(norm, "/boot/kernel.elf");
}

void auth_lower_copy(char *dst, size_t cap, const char *src) {
    size_t i = 0;
    if (dst == 0 || cap == 0) {
        return;
    }
    if (src != 0) {
        while (i + 1U < cap && src[i] != '\0') {
            dst[i] = auth_ascii_lower(src[i]);
            i++;
        }
    }
    dst[i] = '\0';
}

int auth_name_valid(const char *name) {
    if (name == 0 || name[0] == '\0') {
        return 0;
    }
    size_t n = 0;
    while (name[n] != '\0') {
        char c = name[n];
        int ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                 (c >= '0' && c <= '9') || c == '_' || c == '-';
        if (!ok) {
            return 0;
        }
        n++;
        if (n + 1U >= AUTH_MAX_NAME) {
            return 0;
        }
    }
    return 1;
}

void auth_emit_amber(const char *s) {
    if (!shell_is_capturing()) {
        shell_emit_raw_puts("\x1b[38;2;210;153;34m");
    }
    shell_emit_raw_puts(s);
}

void auth_emit_green(const char *s) {
    if (!shell_is_capturing()) {
        shell_emit_raw_puts("\x1b[38;2;126;231;135m");
    }
    shell_emit_raw_puts(s);
}

void auth_emit_green_int(int v) {
    if (!shell_is_capturing()) {
        shell_emit_raw_puts("\x1b[38;2;126;231;135m");
    }
    if (v < 0) {
        shell_emit_raw_putc('-');
        v = -v;
    }
    shell_emit_raw_put_dec((unsigned long long)v);
}

void auth_emit_newline(void) {
    shell_emit_raw_putc('\n');
    if (!shell_is_capturing()) {
        shell_emit_raw_puts("\x1b[0m");
    }
}

int auth_find_user_index(const char *name) {
    if (name == 0 || name[0] == '\0') {
        return -1;
    }
    char lower[AUTH_MAX_NAME];
    auth_lower_copy(lower, sizeof(lower), name);
    for (int i = 0; i < user_count; i++) {
        if (user_table[i].active && auth_text_equal(user_table[i].username, lower)) {
            return i;
        }
    }
    return -1;
}

void auth_normalize_perm_path(const char *path, char *out, size_t cap) {
    store_normalize_path(path, out, cap);
    if (out[0] == '\0') {
        auth_text_copy(out, cap, "/");
    }
}

auth_perm_entry_t *auth_find_perm(const char *norm_path) {
    for (int i = 0; i < perm_count; i++) {
        if (auth_text_equal(perm_table[i].path, norm_path)) {
            return &perm_table[i];
        }
    }
    return 0;
}

auth_perm_entry_t *auth_find_or_add_perm(const char *norm_path, int create) {
    auth_perm_entry_t *existing = auth_find_perm(norm_path);
    if (existing != 0) {
        return existing;
    }
    if (!create || perm_count >= AUTH_MAX_PERMS) {
        return 0;
    }
    auth_perm_entry_t *entry = &perm_table[perm_count++];
    auth_text_copy(entry->path, sizeof(entry->path), norm_path);
    auth_text_copy(entry->owner, sizeof(entry->owner), "root");
    entry->allow_read = 1;
    entry->allow_write = 0;
    return entry;
}
