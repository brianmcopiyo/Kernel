#include "store.h"
#include <stdint.h>
#include "../fs/vfs.h"
#include "../net/net.h"
#include "shell.h"

#define STORE_REGISTRY_PATH "/packages.db"
#define STORE_HTTP_MAX 4096U

struct installed_package {
    char name[STORE_NAME_MAX];
    unsigned int version;
    int signed_package;
};

static struct installed_package installed_table[STORE_CATALOG_MAX];
static size_t installed_count = 0;
static int unsigned_allowed = 1;
static char last_error[80];
static char http_body[STORE_HTTP_MAX];

static void set_error(const char *text) {
    size_t i = 0;
    while (text[i] != '\0' && i + 1U < sizeof(last_error)) {
        last_error[i] = text[i];
        i++;
    }
    last_error[i] = '\0';
}

const char *store_last_error(void) {
    return last_error;
}

static size_t text_len(const char *s) {
    size_t n = 0;
    while (s[n] != '\0') {
        n++;
    }
    return n;
}

static int text_equal(const char *a, const char *b) {
    while (*a != '\0' && *b != '\0') {
        if (*a != *b) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static void copy_text(char *dst, const char *src, size_t cap) {
    if (cap == 0) {
        return;
    }
    size_t i = 0;
    while (i + 1U < cap && src[i] != '\0') {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

static int name_ok(const char *name) {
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

static int parse_uint(const char *s, unsigned int *out) {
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

static void append_text(char *dst, size_t cap, size_t *pos, const char *src) {
    for (size_t i = 0; src[i] != '\0' && *pos + 1U < cap; i++) {
        dst[(*pos)++] = src[i];
    }
    dst[*pos] = '\0';
}

static void append_uint(char *dst, size_t cap, size_t *pos, unsigned int value) {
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

static void package_path(const char *name, char *out, size_t cap) {
    size_t pos = 0;
    append_text(out, cap, &pos, "/pkg.");
    append_text(out, cap, &pos, name);
}

static uint32_t fnv_feed(uint32_t hash, const uint8_t *data, size_t len) {
    for (size_t i = 0; i < len; i++) {
        hash ^= data[i];
        hash *= 16777619U;
    }
    return hash;
}

static uint32_t package_signature(const char *name, const char *version, const char *payload, size_t len) {
    uint32_t hash = 2166136261U;
    const char *key = "store-key";
    hash = fnv_feed(hash, (const uint8_t *)key, text_len(key));
    hash = fnv_feed(hash, (const uint8_t *)name, text_len(name));
    hash = fnv_feed(hash, (const uint8_t *)version, text_len(version));
    hash = fnv_feed(hash, (const uint8_t *)payload, len);
    return hash;
}

static void format_hex8(uint32_t value, char *out) {
    static const char hex[] = "0123456789abcdef";
    for (int i = 7; i >= 0; i--) {
        out[i] = hex[value & 0xFU];
        value >>= 4;
    }
    out[8] = '\0';
}

static int hex_equal(const char *a, const char *b) {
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

static int load_registry(void) {
    installed_count = 0;
    if (!vfs_is_mounted()) {
        set_error("Filesystem not mounted.");
        return -1;
    }
    char buf[STORE_HTTP_MAX];
    size_t len = 0;
    if (vfs_read_file(STORE_REGISTRY_PATH, buf, sizeof(buf) - 1U, &len) != 0) {
        return 0;
    }
    buf[len] = '\0';
    size_t i = 0;
    while (i < len && installed_count < STORE_CATALOG_MAX) {
        while (i < len && (buf[i] == '\n' || buf[i] == '\r' || buf[i] == ' ')) {
            i++;
        }
        if (i >= len) {
            break;
        }
        char name[STORE_NAME_MAX];
        size_t n = 0;
        while (i < len && buf[i] != ' ' && buf[i] != '\n' && buf[i] != '\r') {
            if (n + 1U < sizeof(name)) {
                name[n++] = buf[i];
            }
            i++;
        }
        name[n] = '\0';
        while (i < len && buf[i] == ' ') {
            i++;
        }
        unsigned int version = 0;
        while (i < len && buf[i] >= '0' && buf[i] <= '9') {
            version = (version * 10U) + (unsigned int)(buf[i] - '0');
            i++;
        }
        while (i < len && buf[i] == ' ') {
            i++;
        }
        int signed_package = 0;
        if (i < len && buf[i] == '1') {
            signed_package = 1;
        }
        while (i < len && buf[i] != '\n') {
            i++;
        }
        if (name[0] != '\0') {
            copy_text(installed_table[installed_count].name, name, sizeof(installed_table[installed_count].name));
            installed_table[installed_count].version = version;
            installed_table[installed_count].signed_package = signed_package;
            installed_count++;
        }
    }
    return 0;
}

static int save_registry(void) {
    char buf[STORE_HTTP_MAX];
    size_t pos = 0;
    buf[0] = '\0';
    for (size_t i = 0; i < installed_count; i++) {
        append_text(buf, sizeof(buf), &pos, installed_table[i].name);
        append_text(buf, sizeof(buf), &pos, " ");
        append_uint(buf, sizeof(buf), &pos, installed_table[i].version);
        append_text(buf, sizeof(buf), &pos, " ");
        append_text(buf, sizeof(buf), &pos, installed_table[i].signed_package ? "1" : "0");
        append_text(buf, sizeof(buf), &pos, "\n");
    }
    if (vfs_write_file(STORE_REGISTRY_PATH, buf, pos) != 0) {
        set_error("Registry write failed.");
        return -1;
    }
    return 0;
}

static int find_installed(const char *name) {
    for (size_t i = 0; i < installed_count; i++) {
        if (text_equal(installed_table[i].name, name)) {
            return (int)i;
        }
    }
    return -1;
}

static int parse_server(uint8_t ip[4], uint16_t *port) {
    ip[0] = 10;
    ip[1] = 0;
    ip[2] = 2;
    ip[3] = 2;
    *port = 8080;
    const char *host = shell_get_var("STORE_HOST");
    if (host != 0 && host[0] != '\0') {
        uint8_t parsed[4] = {0, 0, 0, 0};
        int part = 0;
        int digits = 0;
        unsigned int value = 0;
        for (size_t i = 0;; i++) {
            char c = host[i];
            if (c >= '0' && c <= '9') {
                value = (value * 10U) + (unsigned int)(c - '0');
                digits++;
                if (value > 255U) {
                    break;
                }
            } else if (c == '.' || c == '\0') {
                if (digits == 0 || part > 3) {
                    break;
                }
                parsed[part++] = (uint8_t)value;
                value = 0;
                digits = 0;
                if (c == '\0') {
                    if (part == 4) {
                        for (int k = 0; k < 4; k++) {
                            ip[k] = parsed[k];
                        }
                    }
                    break;
                }
            } else {
                break;
            }
        }
    }
    const char *port_text = shell_get_var("STORE_PORT");
    if (port_text != 0 && port_text[0] != '\0') {
        unsigned int value = 0;
        if (parse_uint(port_text, &value) == 0 && value > 0 && value < 65536U) {
            *port = (uint16_t)value;
        }
    }
    return 0;
}

static int fetch_path(const char *path, char *out, size_t cap, size_t *out_len) {
    if (!net_ready()) {
        set_error("Network unavailable.");
        return -1;
    }
    uint8_t ip[4];
    uint16_t port = 8080;
    parse_server(ip, &port);
    int status = 0;
    if (net_http_get(ip, port, path, out, cap, out_len, &status) != 0) {
        if (status == 404) {
            set_error("Package not found.");
        } else {
            set_error("App server request failed.");
        }
        return -1;
    }
    return 0;
}

static int parse_catalog_line(const char *line, struct store_catalog_entry *entry) {
    size_t i = 0;
    size_t n = 0;
    while (line[i] == ' ') {
        i++;
    }
    while (line[i] != '\0' && line[i] != ' ' && n + 1U < sizeof(entry->name)) {
        entry->name[n++] = line[i++];
    }
    entry->name[n] = '\0';
    if (entry->name[0] == '\0') {
        return -1;
    }
    while (line[i] == ' ') {
        i++;
    }
    entry->version = 0;
    if (line[i] < '0' || line[i] > '9') {
        return -1;
    }
    while (line[i] >= '0' && line[i] <= '9') {
        entry->version = (entry->version * 10U) + (unsigned int)(line[i] - '0');
        i++;
    }
    while (line[i] == ' ') {
        i++;
    }
    entry->signed_package = (line[i] == '1') ? 1 : 0;
    entry->installed = 0;
    entry->installed_version = 0;
    return 0;
}

int store_list(struct store_catalog_entry *entries, size_t cap, size_t *out_count) {
    last_error[0] = '\0';
    if (entries == 0 || out_count == 0) {
        set_error("Invalid catalog request.");
        return -1;
    }
    if (load_registry() != 0) {
        return -1;
    }
    size_t len = 0;
    if (fetch_path("/catalog", http_body, sizeof(http_body), &len) != 0) {
        return -1;
    }
    size_t count = 0;
    size_t i = 0;
    while (i < len && count < cap) {
        char line[80];
        size_t llen = 0;
        while (i < len && http_body[i] != '\n' && http_body[i] != '\r') {
            if (llen + 1U < sizeof(line)) {
                line[llen++] = http_body[i];
            }
            i++;
        }
        line[llen] = '\0';
        while (i < len && (http_body[i] == '\n' || http_body[i] == '\r')) {
            i++;
        }
        if (llen == 0) {
            continue;
        }
        if (parse_catalog_line(line, &entries[count]) != 0) {
            continue;
        }
        int idx = find_installed(entries[count].name);
        if (idx >= 0) {
            entries[count].installed = 1;
            entries[count].installed_version = installed_table[idx].version;
        }
        count++;
    }
    *out_count = count;
    return 0;
}

static int field_value(const char *body, size_t len, const char *key, char *out, size_t cap) {
    size_t key_len = text_len(key);
    size_t i = 0;
    while (i < len) {
        size_t start = i;
        int match = 1;
        for (size_t k = 0; k < key_len; k++) {
            if (start + k >= len || body[start + k] != key[k]) {
                match = 0;
                break;
            }
        }
        if (match && start + key_len < len && body[start + key_len] == '=') {
            size_t p = start + key_len + 1U;
            size_t n = 0;
            while (p < len && body[p] != '\n' && body[p] != '\r' && n + 1U < cap) {
                out[n++] = body[p++];
            }
            out[n] = '\0';
            return 0;
        }
        while (i < len && body[i] != '\n') {
            i++;
        }
        if (i < len && body[i] == '\n') {
            i++;
        }
        if (start + 8U <= len) {
            int payload = 1;
            const char *mark = "payload:";
            for (size_t k = 0; k < 8U; k++) {
                if (body[start + k] != mark[k]) {
                    payload = 0;
                    break;
                }
            }
            if (payload) {
                break;
            }
        }
    }
    out[0] = '\0';
    return -1;
}

static int payload_view(const char *body, size_t len, const char **out_payload, size_t *out_len) {
    const char *mark = "payload:\n";
    for (size_t i = 0; i + 9U <= len; i++) {
        int match = 1;
        for (size_t k = 0; k < 9U; k++) {
            if (body[i + k] != mark[k]) {
                match = 0;
                break;
            }
        }
        if (match && (i == 0 || body[i - 1U] == '\n')) {
            *out_payload = body + i + 9U;
            *out_len = len - (i + 9U);
            return 0;
        }
    }
    const char *mark_cr = "payload:\r\n";
    for (size_t i = 0; i + 10U <= len; i++) {
        int match = 1;
        for (size_t k = 0; k < 10U; k++) {
            if (body[i + k] != mark_cr[k]) {
                match = 0;
                break;
            }
        }
        if (match && (i == 0 || body[i - 1U] == '\n')) {
            *out_payload = body + i + 10U;
            *out_len = len - (i + 10U);
            return 0;
        }
    }
    return -1;
}

static int download_package(const char *name, char *payload_out, size_t payload_cap, size_t *payload_len,
                            unsigned int *version, int *signed_package) {
    if (!name_ok(name)) {
        set_error("Invalid package name.");
        return -1;
    }
    char path[48];
    size_t pos = 0;
    path[0] = '\0';
    append_text(path, sizeof(path), &pos, "/package/");
    append_text(path, sizeof(path), &pos, name);
    size_t len = 0;
    if (fetch_path(path, http_body, sizeof(http_body), &len) != 0) {
        return -1;
    }

    char field_name[STORE_NAME_MAX];
    char field_version[STORE_VERSION_MAX];
    char field_signed[8];
    char field_signature[16];
    if (field_value(http_body, len, "name", field_name, sizeof(field_name)) != 0 ||
        field_value(http_body, len, "version", field_version, sizeof(field_version)) != 0 ||
        field_value(http_body, len, "signed", field_signed, sizeof(field_signed)) != 0) {
        set_error("Invalid package metadata.");
        return -1;
    }
    if (!text_equal(field_name, name)) {
        set_error("Package name mismatch.");
        return -1;
    }
    if (parse_uint(field_version, version) != 0) {
        set_error("Invalid package version.");
        return -1;
    }
    *signed_package = (field_signed[0] == '1') ? 1 : 0;

    const char *payload = 0;
    size_t plen = 0;
    if (payload_view(http_body, len, &payload, &plen) != 0) {
        set_error("Package payload missing.");
        return -1;
    }
    if (plen > payload_cap) {
        set_error("Package payload too large.");
        return -1;
    }

    if (*signed_package) {
        if (field_value(http_body, len, "signature", field_signature, sizeof(field_signature)) != 0) {
            set_error("Package signature missing.");
            return -1;
        }
        char expect[9];
        format_hex8(package_signature(field_name, field_version, payload, plen), expect);
        if (!hex_equal(field_signature, expect)) {
            set_error("Package signature invalid.");
            return -1;
        }
    } else if (!unsigned_allowed) {
        set_error("Unsigned packages are not permitted.");
        return -1;
    }

    for (size_t i = 0; i < plen; i++) {
        payload_out[i] = payload[i];
    }
    *payload_len = plen;
    return 0;
}

static int write_installed(const char *name, unsigned int version, int signed_package, const char *payload, size_t len, int replace) {
    char path[32];
    package_path(name, path, sizeof(path));
    if (vfs_write_file(path, payload, len) != 0) {
        set_error("Package write failed.");
        return -1;
    }
    int idx = find_installed(name);
    if (idx < 0) {
        if (installed_count >= STORE_CATALOG_MAX) {
            set_error("Installed package table full.");
            return -1;
        }
        idx = (int)installed_count++;
        copy_text(installed_table[idx].name, name, sizeof(installed_table[idx].name));
    } else if (!replace) {
        set_error("Package already installed.");
        return -1;
    }
    installed_table[idx].version = version;
    installed_table[idx].signed_package = signed_package;
    return save_registry();
}

int store_install(const char *name, unsigned int *out_version, int *out_signed) {
    last_error[0] = '\0';
    if (load_registry() != 0) {
        return -1;
    }
    if (!name_ok(name)) {
        set_error("Invalid package name.");
        return -1;
    }
    if (find_installed(name) >= 0) {
        set_error("Package already installed.");
        return -1;
    }
    char payload[STORE_PAYLOAD_MAX];
    size_t plen = 0;
    unsigned int version = 0;
    int signed_package = 0;
    if (download_package(name, payload, sizeof(payload), &plen, &version, &signed_package) != 0) {
        return -1;
    }
    if (write_installed(name, version, signed_package, payload, plen, 0) != 0) {
        return -1;
    }
    if (out_version != 0) {
        *out_version = version;
    }
    if (out_signed != 0) {
        *out_signed = signed_package;
    }
    return 0;
}

static int update_one(const char *name, unsigned int *out_version, int *out_changed) {
    int idx = find_installed(name);
    if (idx < 0) {
        set_error("Package not installed.");
        return -1;
    }
    char payload[STORE_PAYLOAD_MAX];
    size_t plen = 0;
    unsigned int version = 0;
    int signed_package = 0;
    if (download_package(name, payload, sizeof(payload), &plen, &version, &signed_package) != 0) {
        return -1;
    }
    if (version <= installed_table[idx].version) {
        if (out_version != 0) {
            *out_version = installed_table[idx].version;
        }
        if (out_changed != 0) {
            *out_changed = 0;
        }
        return 0;
    }
    if (write_installed(name, version, signed_package, payload, plen, 1) != 0) {
        return -1;
    }
    if (out_version != 0) {
        *out_version = version;
    }
    if (out_changed != 0) {
        *out_changed = 1;
    }
    return 0;
}

int store_update(const char *name, unsigned int *out_version, int *out_changed) {
    last_error[0] = '\0';
    if (load_registry() != 0) {
        return -1;
    }
    if (name != 0 && name[0] != '\0') {
        return update_one(name, out_version, out_changed);
    }
    if (installed_count == 0) {
        set_error("No installed packages.");
        return -1;
    }
    int changed_any = 0;
    unsigned int last_version = 0;
    size_t count = installed_count;
    char names[STORE_CATALOG_MAX][STORE_NAME_MAX];
    for (size_t i = 0; i < count; i++) {
        copy_text(names[i], installed_table[i].name, sizeof(names[i]));
    }
    for (size_t i = 0; i < count; i++) {
        unsigned int version = 0;
        int changed = 0;
        if (update_one(names[i], &version, &changed) != 0) {
            return -1;
        }
        if (changed) {
            changed_any = 1;
            last_version = version;
        }
    }
    if (out_changed != 0) {
        *out_changed = changed_any;
    }
    if (out_version != 0) {
        *out_version = last_version;
    }
    return 0;
}

int store_remove(const char *name) {
    last_error[0] = '\0';
    if (load_registry() != 0) {
        return -1;
    }
    if (!name_ok(name)) {
        set_error("Invalid package name.");
        return -1;
    }
    int idx = find_installed(name);
    if (idx < 0) {
        set_error("Package not installed.");
        return -1;
    }
    char path[32];
    package_path(name, path, sizeof(path));
    (void)vfs_delete_file(path);
    for (size_t i = (size_t)idx; i + 1U < installed_count; i++) {
        installed_table[i] = installed_table[i + 1U];
    }
    installed_count--;
    return save_registry();
}

int store_set_unsigned_allowed(int allowed) {
    unsigned_allowed = allowed ? 1 : 0;
    return 0;
}

int store_unsigned_allowed(void) {
    return unsigned_allowed;
}
