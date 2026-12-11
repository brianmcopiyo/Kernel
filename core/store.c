#include "store.h"
#include <stdint.h>
#include "../fs/vfs.h"
#include "../net/net.h"
#include "../drivers/console/console.h"
#include "shell.h"
#include "auth.h"
#include "smp.h"

#define STORE_REGISTRY_PATH "/packages.db"
#define STORE_HTTP_MAX 4096U
#define STORE_ARCHIVE_MAX 8U

struct installed_package {
    char name[STORE_NAME_MAX];
    unsigned int version;
    int signed_package;
};

struct archive_entry {
    char path[VFS_PATH_MAX];
    char content[128];
    size_t content_len;
    int is_dir;
};

struct package_image {
    char payload[STORE_PAYLOAD_MAX];
    size_t payload_len;
    unsigned int version;
    int signed_package;
    char path[VFS_PATH_MAX];
    char allow[96];
    char files[128];
    struct archive_entry entries[STORE_ARCHIVE_MAX];
    size_t entry_count;
    int archive;
};

static spinlock_t store_lock;
static struct installed_package installed_table[STORE_CATALOG_MAX];
static size_t installed_count = 0;
static int unsigned_allowed = 1;
static int session_active = 0;
static char last_error[80];
static char http_body[STORE_HTTP_MAX];

int store_system_pending(unsigned int *out_version, char *out_path, size_t path_cap);
static void load_allow(const char *name, char *out, size_t cap);
static int find_installed(const char *name);
static void store_emit_label(const char *s);
static void store_emit_data(const char *s);
static int text_contains(const char *hay, const char *needle);

static void set_error(const char *text) {
    size_t i = 0;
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

static void sidecar_path(const char *name, const char *suffix, char *out, size_t cap) {
    size_t pos = 0;
    append_text(out, cap, &pos, "/pkg.");
    append_text(out, cap, &pos, name);
    append_text(out, cap, &pos, suffix);
}

static uint32_t fnv_feed(uint32_t hash, const uint8_t *data, size_t len) {
    for (size_t i = 0; i < len; i++) {
        hash ^= data[i];
        hash *= 16777619U;
    }
    return hash;
}

static uint32_t package_signature(const char *name, const char *version, const char *payload, size_t len,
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

static uint32_t checksum_bytes(const char *data, size_t len) {
    uint32_t hash = 2166136261U;
    size_t i;
    for (i = 0; i < len; i++) {
        hash ^= (unsigned char)data[i];
        hash *= 16777619U;
    }
    return hash;
}

static int checksum_valid(const char *data, size_t len) {
    size_t end = len;
    size_t line_start;
    size_t i;
    uint32_t stored = 0;
    int digits = 0;
    if (data == 0 || len == 0) {
        return 1;
    }
    if (data[end - 1U] == '\n') {
        end--;
    }
    line_start = end;
    while (line_start > 0 && data[line_start - 1U] != '\n') {
        line_start--;
    }
    if (line_start + 10U > len || data[line_start] != '#') {
        return 1;
    }
    if (data[line_start + 1U] != 'c' || data[line_start + 2U] != 'h' ||
        data[line_start + 3U] != 'e' || data[line_start + 4U] != 'c' ||
        data[line_start + 5U] != 'k' || data[line_start + 6U] != 's' ||
        data[line_start + 7U] != 'u' || data[line_start + 8U] != 'm' ||
        data[line_start + 9U] != ' ') {
        return 1;
    }
    for (i = line_start + 10U; i < end; i++) {
        if (data[i] < '0' || data[i] > '9') {
            return 0;
        }
        stored = stored * 10U + (uint32_t)(data[i] - '0');
        digits++;
    }
    if (digits == 0) {
        return 0;
    }
    return stored == checksum_bytes(data, line_start) ? 1 : 0;
}

static int persist_registry_file(const char *path, const char *data, size_t len) {
    char packed[STORE_HTTP_MAX];
    char check[STORE_HTTP_MAX];
    size_t got = 0;
    size_t packed_len;
    uint32_t sum;
    char digits[12];
    int n = 0;
    const char *prefix = "#checksum ";
    size_t p = 0;
    if (path == 0 || data == 0 || len >= sizeof(packed) - 24U) {
        return -1;
    }
    for (size_t i = 0; i < len; i++) {
        packed[i] = data[i];
    }
    packed_len = len;
    sum = checksum_bytes(data, len);
    while (prefix[p] != '\0') {
        packed[packed_len++] = prefix[p++];
    }
    if (sum == 0U) {
        packed[packed_len++] = '0';
    } else {
        while (sum > 0U && n < 11) {
            digits[n++] = (char)('0' + (sum % 10U));
            sum /= 10U;
        }
        while (n > 0) {
            packed[packed_len++] = digits[--n];
        }
    }
    packed[packed_len++] = '\n';
    if (vfs_write_file(path, packed, packed_len) != 0) {
        return -1;
    }
    if (vfs_read_file(path, check, sizeof(check), &got) != 0 || got != packed_len) {
        return -1;
    }
    for (size_t i = 0; i < packed_len; i++) {
        if (check[i] != packed[i]) {
            return -1;
        }
    }
    return checksum_valid(check, got) ? 0 : -1;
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
    if (!checksum_valid(buf, len)) {
        return 0;
    }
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
        int truncated = 0;
        while (i < len && buf[i] != ' ' && buf[i] != '\n' && buf[i] != '\r') {
            if (n + 1U < sizeof(name)) {
                name[n++] = buf[i];
            } else {
                truncated = 1;
            }
            i++;
        }
        name[n] = '\0';
        while (i < len && buf[i] == ' ') {
            i++;
        }
        unsigned int version = 0;
        int digits = 0;
        while (i < len && buf[i] >= '0' && buf[i] <= '9') {
            version = (version * 10U) + (unsigned int)(buf[i] - '0');
            digits++;
            i++;
        }
        while (i < len && buf[i] == ' ') {
            i++;
        }
        int signed_package = -1;
        if (i < len && (buf[i] == '0' || buf[i] == '1')) {
            signed_package = buf[i] == '1' ? 1 : 0;
            i++;
        }
        while (i < len && buf[i] != '\n') {
            i++;
        }
        if (truncated || !name_ok(name) || digits == 0 || signed_package < 0 || text_equal(name, "system")) {
            continue;
        }
        if (find_installed(name) >= 0) {
            continue;
        }
        copy_text(installed_table[installed_count].name, name, sizeof(installed_table[installed_count].name));
        installed_table[installed_count].version = version == 0 ? 1U : version;
        installed_table[installed_count].signed_package = signed_package;
        installed_count++;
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
    if (persist_registry_file(STORE_REGISTRY_PATH, buf, pos) != 0) {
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
    spinlock_acquire(&store_lock);
    last_error[0] = '\0';
    if (entries == 0 || out_count == 0) {
        set_error("Invalid catalog request.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (load_registry() != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    size_t len = 0;
    if (fetch_path("/catalog", http_body, sizeof(http_body), &len) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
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
        entries[count].pending = 0;
        entries[count].pending_version = 0;
        if (text_equal(entries[count].name, "system")) {
            unsigned int pending_version = 0;
            entries[count].installed = 1;
            entries[count].installed_version = STORE_SYSTEM_VERSION;
            entries[count].signed_package = 1;
            if (store_system_pending(&pending_version, 0, 0)) {
                entries[count].pending = 1;
                entries[count].pending_version = pending_version;
            }
        }
        if (text_equal(entries[count].name, "store")) {
            int store_idx = find_installed("store");
            entries[count].installed = 1;
            entries[count].installed_version = store_idx >= 0 ? installed_table[store_idx].version : STORE_APP_VERSION;
        }
        count++;
    }
    int have_system = 0;
    for (size_t s = 0; s < count; s++) {
        if (text_equal(entries[s].name, "system")) {
            have_system = 1;
            break;
        }
    }
    if (!have_system && cap > 0) {
        if (count >= cap) {
            count = cap - 1U;
        }
        copy_text(entries[count].name, "system", sizeof(entries[count].name));
        entries[count].version = STORE_SYSTEM_VERSION;
        entries[count].signed_package = 1;
        entries[count].installed = 1;
        entries[count].installed_version = STORE_SYSTEM_VERSION;
        entries[count].pending = 0;
        entries[count].pending_version = 0;
        unsigned int pending_version = 0;
        if (store_system_pending(&pending_version, 0, 0)) {
            entries[count].pending = 1;
            entries[count].pending_version = pending_version;
        }
        count++;
    }
    int have_store = 0;
    for (size_t s = 0; s < count; s++) {
        if (text_equal(entries[s].name, "store")) {
            have_store = 1;
            break;
        }
    }
    if (!have_store && cap > 0) {
        if (count >= cap) {
            count = cap - 1U;
        }
        copy_text(entries[count].name, "store", sizeof(entries[count].name));
        entries[count].version = STORE_APP_VERSION;
        entries[count].signed_package = 1;
        entries[count].installed = 1;
        int store_idx = find_installed("store");
        entries[count].installed_version = store_idx >= 0 ? installed_table[store_idx].version : STORE_APP_VERSION;
        entries[count].pending = 0;
        entries[count].pending_version = 0;
        count++;
    }
    *out_count = count;
    do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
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

static int path_starts(const char *text, const char *prefix) {
    size_t i = 0;
    while (prefix[i] != '\0') {
        if (text[i] != prefix[i]) {
            return 0;
        }
        i++;
    }
    return 1;
}

static int reject_path(const char *path) {
    if (path == 0 || path[0] == '\0') {
        return 0;
    }
    if (!vfs_path_allowed(path, VFS_OP_WRITE)) {
        set_error("Package targets a protected path.");
        return -1;
    }
    return 0;
}

static int scan_payload_paths(const char *payload, size_t len) {
    size_t i = 0;
    while (i < len) {
        while (i < len && (payload[i] == ' ' || payload[i] == '\n' || payload[i] == '\r' || payload[i] == '\t')) {
            i++;
        }
        char token[VFS_PATH_MAX];
        size_t n = 0;
        int pathish = 0;
        while (i < len && payload[i] != ' ' && payload[i] != '\n' && payload[i] != '\r' && payload[i] != '\t') {
            char c = payload[i++];
            if (c == '/' || c == '\\') {
                pathish = 1;
            }
            if (n + 1U < sizeof(token)) {
                token[n++] = c;
            }
        }
        token[n] = '\0';
        if (n >= 2U && token[0] == '.' && token[1] == '.') {
            pathish = 1;
        }
        if (pathish && reject_path(token) != 0) {
            return -1;
        }
    }
    return 0;
}

static int check_file_list(const char *files) {
    size_t i = 0;
    while (files[i] != '\0') {
        while (files[i] == ' ' || files[i] == ',') {
            i++;
        }
        if (files[i] == '\0') {
            break;
        }
        char item[VFS_PATH_MAX];
        size_t n = 0;
        while (files[i] != '\0' && files[i] != ',') {
            if (n + 1U < sizeof(item)) {
                item[n++] = files[i];
            }
            i++;
        }
        while (n > 0 && item[n - 1U] == ' ') {
            n--;
        }
        item[n] = '\0';
        if (reject_path(item) != 0) {
            return -1;
        }
    }
    return 0;
}

static int parse_archive(struct package_image *image) {
    image->archive = 0;
    image->entry_count = 0;
    const char *payload = image->payload;
    size_t len = image->payload_len;
    if (len < 8U || !path_starts(payload, "archive\n")) {
        if (!(len >= 9U && path_starts(payload, "archive\r\n"))) {
            return 0;
        }
    }
    image->archive = 1;
    size_t i = 0;
    while (i < len && payload[i] != '\n') {
        i++;
    }
    if (i < len && payload[i] == '\n') {
        i++;
    }
    while (i < len) {
        while (i < len && (payload[i] == '\n' || payload[i] == '\r')) {
            i++;
        }
        if (i >= len) {
            break;
        }
        char line[160];
        size_t llen = 0;
        while (i < len && payload[i] != '\n' && payload[i] != '\r') {
            if (llen + 1U < sizeof(line)) {
                line[llen++] = payload[i];
            }
            i++;
        }
        line[llen] = '\0';
        if (llen == 0) {
            continue;
        }
        if (image->entry_count >= STORE_ARCHIVE_MAX) {
            set_error("Package archive is too large.");
            return -1;
        }
        struct archive_entry *entry = &image->entries[image->entry_count];
        entry->content[0] = '\0';
        entry->content_len = 0;
        entry->is_dir = 0;
        size_t p = 0;
        if (path_starts(line, "dir ")) {
            entry->is_dir = 1;
            p = 4;
        } else if (path_starts(line, "file ")) {
            p = 5;
        } else {
            set_error("Invalid package archive.");
            return -1;
        }
        while (line[p] == ' ') {
            p++;
        }
        size_t n = 0;
        while (line[p] != '\0' && line[p] != ' ' && n + 1U < sizeof(entry->path)) {
            entry->path[n++] = line[p++];
        }
        entry->path[n] = '\0';
        if (entry->path[0] == '\0') {
            set_error("Invalid package archive.");
            return -1;
        }
        if (reject_path(entry->path) != 0) {
            return -1;
        }
        if (!entry->is_dir) {
            while (line[p] == ' ') {
                p++;
            }
            size_t c = 0;
            while (line[p] != '\0' && c + 1U < sizeof(entry->content)) {
                entry->content[c++] = line[p++];
            }
            entry->content[c] = '\0';
            entry->content_len = c;
        }
        image->entry_count++;
    }
    return 0;
}

static int validate_image(struct package_image *image) {
    vfs_set_app_policy(image->signed_package, image->allow);
    if (reject_path(image->path) != 0) {
        return -1;
    }
    if (image->files[0] != '\0' && check_file_list(image->files) != 0) {
        return -1;
    }
    if (scan_payload_paths(image->payload, image->payload_len) != 0) {
        return -1;
    }
    return parse_archive(image);
}

static int download_package_ex(const char *name, struct package_image *image, int system_package);

static int download_package(const char *name, struct package_image *image) {
    return download_package_ex(name, image, 0);
}

static int download_package_ex(const char *name, struct package_image *image, int system_package) {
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
    if (parse_uint(field_version, &image->version) != 0) {
        set_error("Invalid package version.");
        return -1;
    }
    image->signed_package = (field_signed[0] == '1') ? 1 : 0;
    image->path[0] = '\0';
    image->allow[0] = '\0';
    image->files[0] = '\0';
    (void)field_value(http_body, len, "path", image->path, sizeof(image->path));
    (void)field_value(http_body, len, "allow", image->allow, sizeof(image->allow));
    (void)field_value(http_body, len, "files", image->files, sizeof(image->files));

    const char *payload = 0;
    size_t plen = 0;
    if (payload_view(http_body, len, &payload, &plen) != 0) {
        set_error("Package payload missing.");
        return -1;
    }
    if (plen > sizeof(image->payload)) {
        set_error("Package payload too large.");
        return -1;
    }

    if (system_package && !image->signed_package) {
        set_error("System updates require a valid signature.");
        return -1;
    }
    if (image->signed_package) {
        if (field_value(http_body, len, "signature", field_signature, sizeof(field_signature)) != 0) {
            set_error("Package signature missing.");
            return -1;
        }
        char expect[9];
        format_hex8(package_signature(field_name, field_version, payload, plen, image->path, image->allow), expect);
        if (!hex_equal(field_signature, expect)) {
            set_error("Package signature invalid.");
            return -1;
        }
    } else if (!unsigned_allowed) {
        set_error("Unsigned packages are not permitted.");
        return -1;
    }

    for (size_t i = 0; i < plen; i++) {
        image->payload[i] = payload[i];
    }
    image->payload_len = plen;
    if (image->path[0] == '\0') {
        package_path(name, image->path, sizeof(image->path));
    }
    if (system_package) {
        return 0;
    }
    return validate_image(image);
}

unsigned int store_system_version(void) {
    return STORE_SYSTEM_VERSION;
}

int store_system_pending(unsigned int *out_version, char *out_path, size_t path_cap) {
    char buf[160];
    size_t len = 0;
    spinlock_acquire(&store_lock);
    if (!vfs_is_mounted()) {
        spinlock_release(&store_lock);
        return 0;
    }
    if (vfs_read_file(STORE_SYSTEM_PENDING_PATH, buf, sizeof(buf) - 1U, &len) != 0) {
        spinlock_release(&store_lock);
        return 0;
    }
    buf[len] = '\0';
    unsigned int version = 0;
    size_t i = 0;
    while (i < len && (buf[i] < '0' || buf[i] > '9')) {
        i++;
    }
    if (i >= len) {
        spinlock_release(&store_lock);
        return 0;
    }
    while (i < len && buf[i] >= '0' && buf[i] <= '9') {
        version = (version * 10U) + (unsigned int)(buf[i] - '0');
        i++;
    }
    if (version == 0) {
        spinlock_release(&store_lock);
        return 0;
    }
    if (!text_contains(buf, STORE_SYSTEM_STAGE_PATH) ||
        !text_contains(buf, STORE_SYSTEM_BOOT_PATH) ||
        !text_contains(buf, STORE_SYSTEM_LIMINE_PATH)) {
        spinlock_release(&store_lock);
        return 0;
    }
    if (out_version != 0) {
        *out_version = version;
    }
    if (out_path != 0 && path_cap > 0) {
        copy_text(out_path, STORE_SYSTEM_STAGE_PATH, path_cap);
    }
    spinlock_release(&store_lock);
    return 1;
}

int store_check(struct store_system_status *out_status) {
    spinlock_acquire(&store_lock);
    last_error[0] = '\0';
    if (out_status == 0) {
        set_error("Invalid system check.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    struct store_catalog_entry entries[STORE_CATALOG_MAX];
    size_t count = 0;
    if (store_list(entries, STORE_CATALOG_MAX, &count) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    out_status->current_version = STORE_SYSTEM_VERSION;
    out_status->available_version = STORE_SYSTEM_VERSION;
    out_status->update_available = 0;
    out_status->pending = 0;
    out_status->pending_version = 0;
    for (size_t i = 0; i < count; i++) {
        if (text_equal(entries[i].name, "system")) {
            out_status->available_version = entries[i].version;
            out_status->update_available = entries[i].version > STORE_SYSTEM_VERSION ? 1 : 0;
            out_status->pending = entries[i].pending;
            out_status->pending_version = entries[i].pending_version;
            break;
        }
    }
    do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
}

static void drop_sidecars(const char *name) {
    char path[40];
    sidecar_path(name, ".acl", path, sizeof(path));
    (void)vfs_delete_file(path);
    sidecar_path(name, ".dst", path, sizeof(path));
    (void)vfs_delete_file(path);
    sidecar_path(name, ".idx", path, sizeof(path));
    (void)vfs_delete_file(path);
}

static void rollback_image(const char *name, const struct package_image *image) {
    char path[40];
    package_path(name, path, sizeof(path));
    (void)vfs_delete_file(path);
    if (image->path[0] != '\0' && !text_equal(image->path, path)) {
        if (!vfs_path_protected(image->path) || vfs_path_allowed(image->path, VFS_OP_WRITE)) {
            (void)vfs_delete_file(image->path);
        }
    }
    for (size_t i = 0; i < image->entry_count; i++) {
        if (!image->entries[i].is_dir) {
            (void)vfs_delete_file(image->entries[i].path);
        }
    }
    for (size_t i = image->entry_count; i > 0; i--) {
        if (image->entries[i - 1U].is_dir) {
            (void)vfs_rmdir(image->entries[i - 1U].path, 0);
        }
    }
    drop_sidecars(name);
}

static int ensure_parents(const char *path) {
    char current[VFS_PATH_MAX];
    size_t n = 0;
    size_t start = 0;
    if (path[0] == '/') {
        current[n++] = '/';
        start = 1;
    }
    for (size_t i = start; path[i] != '\0'; i++) {
        if (path[i] == '/' || path[i] == '\\') {
            current[n] = '\0';
            if (n > 0 && !(n == 1U && current[0] == '/')) {
                struct vfs_file_info info;
                if (vfs_stat(current, &info) != 0) {
                    if (vfs_mkdir(current) != 0) {
                        return -1;
                    }
                }
            }
            if (n + 1U < sizeof(current)) {
                current[n++] = '/';
            }
            continue;
        }
        if (n + 1U < sizeof(current)) {
            current[n++] = path[i];
        }
    }
    current[n] = '\0';
    return 0;
}

static int extract_image(const char *name, const struct package_image *image) {
    char path[40];
    package_path(name, path, sizeof(path));
    vfs_set_app_policy(image->signed_package, image->allow);
    int failed = 0;
    if (image->path[0] != '\0' && !text_equal(image->path, path)) {
        if (ensure_parents(image->path) != 0) {
            failed = 1;
        }
    }
    for (size_t i = 0; !failed && i < image->entry_count; i++) {
        if (ensure_parents(image->entries[i].path) != 0) {
            failed = 1;
        }
    }
    vfs_set_restricted(1);
    if (!failed && vfs_write_file(path, image->payload, image->payload_len) != 0) {
        failed = 1;
    }
    if (!failed && image->path[0] != '\0' && !text_equal(image->path, path)) {
        if (vfs_write_file(image->path, image->payload, image->payload_len) != 0) {
            failed = 1;
        }
    }
    for (size_t i = 0; !failed && i < image->entry_count; i++) {
        if (image->entries[i].is_dir) {
            if (vfs_mkdir(image->entries[i].path) != 0) {
                failed = 1;
            }
        } else if (vfs_write_file(image->entries[i].path, image->entries[i].content, image->entries[i].content_len) != 0) {
            failed = 1;
        }
    }
    vfs_set_restricted(0);
    if (failed) {
        rollback_image(name, image);
        set_error("Package extraction failed.");
        return -1;
    }
    if (image->allow[0] != '\0') {
        sidecar_path(name, ".acl", path, sizeof(path));
        if (vfs_write_file(path, image->allow, text_len(image->allow)) != 0) {
            rollback_image(name, image);
            set_error("Package write failed.");
            return -1;
        }
    }
    package_path(name, path, sizeof(path));
    if (!text_equal(image->path, path)) {
        char dst[40];
        sidecar_path(name, ".dst", dst, sizeof(dst));
        if (vfs_write_file(dst, image->path, text_len(image->path)) != 0) {
            rollback_image(name, image);
            set_error("Package write failed.");
            return -1;
        }
    }
    if (image->entry_count > 0) {
        char idx_body[STORE_PAYLOAD_MAX];
        size_t idx_pos = 0;
        idx_body[0] = '\0';
        for (size_t i = 0; i < image->entry_count; i++) {
            append_text(idx_body, sizeof(idx_body), &idx_pos, image->entries[i].path);
            append_text(idx_body, sizeof(idx_body), &idx_pos, "\n");
        }
        char idx_path[40];
        sidecar_path(name, ".idx", idx_path, sizeof(idx_path));
        if (vfs_write_file(idx_path, idx_body, idx_pos) != 0) {
            rollback_image(name, image);
            set_error("Package write failed.");
            return -1;
        }
    }
    return 0;
}

static void app_dir_path(const char *name, char *out, size_t cap) {
    size_t pos = 0;
    out[0] = '\0';
    append_text(out, cap, &pos, "/apps/");
    append_text(out, cap, &pos, name);
}

static int ensure_app_dir(const char *dir) {
    struct vfs_file_info info;
    if (vfs_stat("/apps", &info) != 0) {
        if (vfs_mkdir("/apps") != 0) {
            return -1;
        }
    }
    if (vfs_stat(dir, &info) != 0) {
        if (vfs_mkdir(dir) != 0) {
            return -1;
        }
    }
    return 0;
}

static int save_app_registry(void);
static void ensure_store_app_dir(void);

static void ensure_store_app_dir(void) {
    struct vfs_file_info info;
    if (vfs_stat("/apps/store", &info) == 0) {
        return;
    }
    if (ensure_app_dir("/apps/store") != 0) {
        return;
    }
    const char *manifest = "name=store\nversion=1\nsigned=1\nentry=app.bin\n";
    (void)vfs_write_file("/apps/store/manifest.cfg", manifest, text_len(manifest));
    (void)vfs_write_file("/apps/store/app.bin", "store app v1\n", 13U);
}

static int write_app_dir(const char *name, const struct package_image *image) {
    if (name == 0 || image == 0 || text_equal(name, "system")) {
        return 0;
    }
    char dir[64];
    app_dir_path(name, dir, sizeof(dir));
    if (ensure_app_dir(dir) != 0) {
        set_error("App directory create failed.");
        return -1;
    }
    char path[96];
    size_t pos = 0;
    path[0] = '\0';
    append_text(path, sizeof(path), &pos, dir);
    append_text(path, sizeof(path), &pos, "/app.bin");
    if (vfs_write_file(path, image->payload, image->payload_len) != 0) {
        set_error("App payload write failed.");
        return -1;
    }
    char manifest[256];
    size_t mpos = 0;
    manifest[0] = '\0';
    append_text(manifest, sizeof(manifest), &mpos, "name=");
    append_text(manifest, sizeof(manifest), &mpos, name);
    append_text(manifest, sizeof(manifest), &mpos, "\nversion=");
    append_uint(manifest, sizeof(manifest), &mpos, image->version);
    append_text(manifest, sizeof(manifest), &mpos, "\nsigned=");
    append_text(manifest, sizeof(manifest), &mpos, image->signed_package ? "1" : "0");
    append_text(manifest, sizeof(manifest), &mpos, "\nentry=app.bin\n");
    if (image->allow[0] != '\0') {
        append_text(manifest, sizeof(manifest), &mpos, "allow=");
        append_text(manifest, sizeof(manifest), &mpos, image->allow);
        append_text(manifest, sizeof(manifest), &mpos, "\n");
    }
    pos = 0;
    path[0] = '\0';
    append_text(path, sizeof(path), &pos, dir);
    append_text(path, sizeof(path), &pos, "/manifest.cfg");
    if (vfs_write_file(path, manifest, mpos) != 0) {
        set_error("App manifest write failed.");
        return -1;
    }
    return save_app_registry();
}

static void remove_app_dir(const char *name) {
    if (name == 0 || text_equal(name, "system")) {
        return;
    }
    char dir[64];
    app_dir_path(name, dir, sizeof(dir));
    char path[96];
    size_t pos = 0;
    path[0] = '\0';
    append_text(path, sizeof(path), &pos, dir);
    append_text(path, sizeof(path), &pos, "/manifest.cfg");
    (void)vfs_delete_file(path);
    pos = 0;
    path[0] = '\0';
    append_text(path, sizeof(path), &pos, dir);
    append_text(path, sizeof(path), &pos, "/app.bin");
    (void)vfs_delete_file(path);
    (void)vfs_rmdir(dir, 1);
}

static int app_path_ok(const char *name, const char *path) {
    char expect[64];
    size_t pos = 0;
    if (name == 0 || path == 0) {
        return 0;
    }
    if (text_equal(name, "system")) {
        return text_equal(path, "/boot") || text_equal(path, "/boot/");
    }
    expect[0] = '\0';
    append_text(expect, sizeof(expect), &pos, "/apps/");
    append_text(expect, sizeof(expect), &pos, name);
    return text_equal(path, expect);
}

static int load_app_registry(void) {
    char buf[STORE_PAYLOAD_MAX];
    size_t len = 0;
    size_t i = 0;
    if (!vfs_is_mounted()) {
        return 0;
    }
    if (vfs_read_file("/apps/registry.db", buf, sizeof(buf) - 1U, &len) != 0) {
        return 0;
    }
    buf[len] = '\0';
    if (!checksum_valid(buf, len)) {
        return 0;
    }
    while (i < len) {
        char line[160];
        size_t lpos = 0;
        char *version_text = 0;
        char *signed_text = 0;
        char *path_text = 0;
        int bars = 0;
        while (i < len && buf[i] != '\n' && lpos + 1U < sizeof(line)) {
            line[lpos++] = buf[i++];
        }
        if (i < len && buf[i] == '\n') {
            i++;
        }
        line[lpos] = '\0';
        if (line[0] == '\0' || line[0] == '\r') {
            continue;
        }
        for (size_t k = 0; line[k] != '\0'; k++) {
            if (line[k] == '|') {
                bars++;
                line[k] = '\0';
                if (version_text == 0) {
                    version_text = &line[k + 1U];
                } else if (signed_text == 0) {
                    signed_text = &line[k + 1U];
                } else if (path_text == 0) {
                    path_text = &line[k + 1U];
                }
            }
        }
        if (bars < 3 || version_text == 0 || signed_text == 0 || path_text == 0) {
            continue;
        }
        if (!name_ok(line) && !text_equal(line, "system")) {
            continue;
        }
        if (signed_text[0] != '0' && signed_text[0] != '1') {
            continue;
        }
        {
            size_t plen = text_len(path_text);
            while (plen > 0 && (path_text[plen - 1U] == '\r' || path_text[plen - 1U] == '|')) {
                path_text[--plen] = '\0';
            }
        }
        if (!app_path_ok(line, path_text)) {
            continue;
        }
    }
    return 0;
}

static int save_app_registry(void) {
    if (!vfs_is_mounted()) {
        return 0;
    }
    if (load_registry() != 0) {
        return -1;
    }
    (void)load_app_registry();
    char out[STORE_PAYLOAD_MAX];
    size_t pos = 0;
    out[0] = '\0';
    append_text(out, sizeof(out), &pos, "system|");
    append_uint(out, sizeof(out), &pos, STORE_SYSTEM_VERSION);
    append_text(out, sizeof(out), &pos, "|1|/boot|\n");
    int have_store = 0;
    for (size_t i = 0; i < installed_count; i++) {
        if (text_equal(installed_table[i].name, "system")) {
            continue;
        }
        if (text_equal(installed_table[i].name, "store")) {
            have_store = 1;
        }
        append_text(out, sizeof(out), &pos, installed_table[i].name);
        append_text(out, sizeof(out), &pos, "|");
        append_uint(out, sizeof(out), &pos, installed_table[i].version);
        append_text(out, sizeof(out), &pos, "|");
        append_text(out, sizeof(out), &pos, installed_table[i].signed_package ? "1" : "0");
        append_text(out, sizeof(out), &pos, "|/apps/");
        append_text(out, sizeof(out), &pos, installed_table[i].name);
        append_text(out, sizeof(out), &pos, "|\n");
    }
    if (!have_store) {
        append_text(out, sizeof(out), &pos, "store|");
        append_uint(out, sizeof(out), &pos, STORE_APP_VERSION);
        append_text(out, sizeof(out), &pos, "|1|/apps/store|\n");
    }
    struct vfs_file_info info;
    if (vfs_stat("/apps", &info) != 0) {
        if (vfs_mkdir("/apps") != 0) {
            set_error("App registry directory failed.");
            return -1;
        }
    }
    if (persist_registry_file("/apps/registry.db", out, pos) != 0) {
        set_error("App registry write failed.");
        return -1;
    }
    return 0;
}

static int write_installed(const char *name, const struct package_image *image, int replace) {
    if (extract_image(name, image) != 0) {
        return -1;
    }
    int idx = find_installed(name);
    if (idx < 0) {
        if (installed_count >= STORE_CATALOG_MAX) {
            rollback_image(name, image);
            set_error("Installed package table full.");
            return -1;
        }
        idx = (int)installed_count++;
        copy_text(installed_table[idx].name, name, sizeof(installed_table[idx].name));
    } else if (!replace) {
        rollback_image(name, image);
        set_error("Package already installed.");
        return -1;
    }
    installed_table[idx].version = image->version;
    installed_table[idx].signed_package = image->signed_package;
    if (save_registry() != 0) {
        return -1;
    }
    return write_app_dir(name, image);
}

static int payload_is_elf(const char *payload, size_t len) {
    if (payload == 0 || len < 20U) {
        return 0;
    }
    const unsigned char *bytes = (const unsigned char *)payload;
    if (bytes[0] != 0x7FU || bytes[1] != (unsigned char)'E' || bytes[2] != (unsigned char)'L' ||
        bytes[3] != (unsigned char)'F') {
        return 0;
    }
    if (bytes[4] != 2U || bytes[5] != 1U) {
        return 0;
    }
    if (bytes[18] != 62U || bytes[19] != 0U) {
        return 0;
    }
    return 1;
}

static int text_contains(const char *hay, const char *needle) {
    size_t i = 0;
    if (hay == 0 || needle == 0 || needle[0] == '\0') {
        return 0;
    }
    while (hay[i] != '\0') {
        size_t k = 0;
        while (needle[k] != '\0' && hay[i + k] == needle[k]) {
            k++;
        }
        if (needle[k] == '\0') {
            return 1;
        }
        i++;
    }
    return 0;
}

static int verify_boot_image(void) {
    char staged[STORE_PAYLOAD_MAX];
    char boot[STORE_PAYLOAD_MAX];
    size_t staged_len = 0;
    size_t boot_len = 0;
    if (vfs_read_file(STORE_SYSTEM_STAGE_PATH, staged, sizeof(staged), &staged_len) != 0) {
        set_error("No staged system update.");
        return -1;
    }
    if (vfs_read_file(STORE_SYSTEM_BOOT_PATH, boot, sizeof(boot), &boot_len) != 0) {
        set_error("Boot image missing.");
        return -1;
    }
    if (staged_len == 0 || staged_len != boot_len || !payload_is_elf(staged, staged_len)) {
        set_error("Staged boot image mismatch.");
        return -1;
    }
    for (size_t i = 0; i < staged_len; i++) {
        if (staged[i] != boot[i]) {
            set_error("Staged boot image mismatch.");
            return -1;
        }
    }
    return 0;
}

static int verify_pending_state(void) {
    char buf[192];
    size_t len = 0;
    if (vfs_read_file(STORE_SYSTEM_PENDING_PATH, buf, sizeof(buf) - 1U, &len) != 0 || len == 0) {
        set_error("System pending state missing.");
        return -1;
    }
    buf[len] = '\0';
    if (!text_contains(buf, STORE_SYSTEM_STAGE_PATH) ||
        !text_contains(buf, STORE_SYSTEM_BOOT_PATH) ||
        !text_contains(buf, STORE_SYSTEM_LIMINE_PATH)) {
        set_error("System pending state is inconsistent.");
        return -1;
    }
    if (verify_boot_image() != 0) {
        return -1;
    }
    {
        char staged[STORE_PAYLOAD_MAX];
        size_t staged_len = 0;
        uint32_t expect;
        uint32_t stored = 0;
        size_t i;
        int found = 0;
        if (vfs_read_file(STORE_SYSTEM_STAGE_PATH, staged, sizeof(staged), &staged_len) != 0) {
            set_error("No staged system update.");
            return -1;
        }
        expect = checksum_bytes(staged, staged_len);
        for (i = 0; i + 9U < len; i++) {
            if (buf[i] == 'c' && buf[i + 1U] == 'h' && buf[i + 2U] == 'e' &&
                buf[i + 3U] == 'c' && buf[i + 4U] == 'k' && buf[i + 5U] == 's' &&
                buf[i + 6U] == 'u' && buf[i + 7U] == 'm' && buf[i + 8U] == ' ') {
                i += 9U;
                while (i < len && buf[i] >= '0' && buf[i] <= '9') {
                    stored = stored * 10U + (uint32_t)(buf[i] - '0');
                    i++;
                    found = 1;
                }
                break;
            }
        }
        if (!found || stored != expect) {
            set_error("System pending checksum mismatch.");
            return -1;
        }
    }
    return 0;
}

static int place_boot_image(void) {
    char buf[STORE_PAYLOAD_MAX];
    size_t len = 0;
    if (vfs_read_file(STORE_SYSTEM_STAGE_PATH, buf, sizeof(buf), &len) != 0) {
        set_error("No staged system update.");
        return -1;
    }
    if (!payload_is_elf(buf, len)) {
        set_error("System update payload is not an ELF image.");
        return -1;
    }
    if (ensure_parents(STORE_SYSTEM_BOOT_PATH) != 0) {
        set_error("Boot path prepare failed.");
        return -1;
    }
    if (vfs_write_file(STORE_SYSTEM_BOOT_PATH, buf, len) != 0) {
        set_error("Boot image write failed.");
        return -1;
    }
    return verify_boot_image();
}

static int stage_system(const struct package_image *image) {
    if (!payload_is_elf(image->payload, image->payload_len)) {
        set_error("System update payload is not an ELF image.");
        return -1;
    }
    if (ensure_parents(STORE_SYSTEM_STAGE_PATH) != 0) {
        set_error("System staging path failed.");
        return -1;
    }
    if (vfs_write_file(STORE_SYSTEM_STAGE_PATH, image->payload, image->payload_len) != 0) {
        set_error("System staging write failed.");
        return -1;
    }
    {
        char staged[STORE_PAYLOAD_MAX];
        size_t staged_len = 0;
        size_t k;
        if (vfs_read_file(STORE_SYSTEM_STAGE_PATH, staged, sizeof(staged), &staged_len) != 0 ||
            staged_len != image->payload_len) {
            set_error("System staging read-back failed.");
            return -1;
        }
        for (k = 0; k < staged_len; k++) {
            if (staged[k] != image->payload[k]) {
                set_error("System staging read-back failed.");
                return -1;
            }
        }
    }
    if (place_boot_image() != 0) {
        (void)vfs_delete_file(STORE_SYSTEM_STAGE_PATH);
        return -1;
    }
    char pending[160];
    size_t pos = 0;
    pending[0] = '\0';
    append_uint(pending, sizeof(pending), &pos, image->version);
    append_text(pending, sizeof(pending), &pos, "\n");
    append_text(pending, sizeof(pending), &pos, STORE_SYSTEM_STAGE_PATH);
    append_text(pending, sizeof(pending), &pos, "\n");
    append_text(pending, sizeof(pending), &pos, STORE_SYSTEM_BOOT_PATH);
    append_text(pending, sizeof(pending), &pos, "\n");
    append_text(pending, sizeof(pending), &pos, STORE_SYSTEM_LIMINE_PATH);
    append_text(pending, sizeof(pending), &pos, "\n");
    append_text(pending, sizeof(pending), &pos, "checksum ");
    append_uint(pending, sizeof(pending), &pos, checksum_bytes(image->payload, image->payload_len));
    append_text(pending, sizeof(pending), &pos, "\n");
    if (vfs_write_file(STORE_SYSTEM_PENDING_PATH, pending, pos) != 0) {
        (void)vfs_delete_file(STORE_SYSTEM_STAGE_PATH);
        (void)vfs_delete_file(STORE_SYSTEM_BOOT_PATH);
        set_error("System pending state write failed.");
        return -1;
    }
    {
        char check[192];
        size_t got = 0;
        size_t k;
        if (vfs_read_file(STORE_SYSTEM_PENDING_PATH, check, sizeof(check), &got) != 0 || got != pos) {
            (void)vfs_delete_file(STORE_SYSTEM_STAGE_PATH);
            (void)vfs_delete_file(STORE_SYSTEM_BOOT_PATH);
            (void)vfs_delete_file(STORE_SYSTEM_PENDING_PATH);
            set_error("System pending state read-back failed.");
            return -1;
        }
        for (k = 0; k < pos; k++) {
            if (check[k] != pending[k]) {
                (void)vfs_delete_file(STORE_SYSTEM_STAGE_PATH);
                (void)vfs_delete_file(STORE_SYSTEM_BOOT_PATH);
                (void)vfs_delete_file(STORE_SYSTEM_PENDING_PATH);
                set_error("System pending state read-back failed.");
                return -1;
            }
        }
    }
    if (verify_pending_state() != 0) {
        (void)vfs_delete_file(STORE_SYSTEM_STAGE_PATH);
        (void)vfs_delete_file(STORE_SYSTEM_BOOT_PATH);
        (void)vfs_delete_file(STORE_SYSTEM_PENDING_PATH);
        return -1;
    }
    return 0;
}

int store_apply(unsigned int *out_version) {
    spinlock_acquire(&store_lock);
    last_error[0] = '\0';
    if (!auth_is_admin()) {
        set_error("Administrator privilege required.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (!vfs_is_mounted()) {
        set_error("Filesystem not mounted.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    unsigned int version = 0;
    if (!store_system_pending(&version, 0, 0)) {
        set_error("No staged system update.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    auth_begin_bypass();
    int placed = place_boot_image();
    if (placed == 0 && verify_pending_state() != 0) {
        placed = -1;
    }
    auth_end_bypass();
    if (placed != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (out_version != 0) {
        *out_version = version;
    }
    do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
}

static int update_system(unsigned int *out_version, int *out_changed) {
    struct package_image image;
    if (download_package_ex("system", &image, 1) != 0) {
        return -1;
    }
    if (image.version <= STORE_SYSTEM_VERSION) {
        if (out_version != 0) {
            *out_version = STORE_SYSTEM_VERSION;
        }
        if (out_changed != 0) {
            *out_changed = 0;
        }
        return 0;
    }
    if (stage_system(&image) != 0) {
        return -1;
    }
    if (out_version != 0) {
        *out_version = image.version;
    }
    if (out_changed != 0) {
        *out_changed = 1;
    }
    return 0;
}

int store_install(const char *name, unsigned int *out_version, int *out_signed) {
    spinlock_acquire(&store_lock);
    last_error[0] = '\0';
    if (!auth_is_admin()) {
        set_error("Administrator privilege required.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (load_registry() != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (!name_ok(name)) {
        set_error("Invalid package name.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (text_equal(name, "system")) {
        set_error("The system package is built in.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (text_equal(name, "store")) {
        set_error("Package already installed.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (find_installed(name) >= 0) {
        set_error("Package already installed.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    struct package_image image;
    if (download_package(name, &image) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    auth_begin_bypass();
    int installed = write_installed(name, &image, 0);
    auth_end_bypass();
    if (installed != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (out_version != 0) {
        *out_version = image.version;
    }
    if (out_signed != 0) {
        *out_signed = image.signed_package;
    }
    do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
}

static int remove_path_allowed(const char *path) {
    if (path == 0 || path[0] == '\0') {
        return 0;
    }
    if (!vfs_path_protected(path)) {
        return 1;
    }
    return vfs_path_allowed(path, VFS_OP_WRITE);
}

static void remove_owned_files(const char *name) {
    char path[40];
    char buf[STORE_PAYLOAD_MAX];
    size_t len = 0;
    int idx = find_installed(name);
    char allow[96];
    load_allow(name, allow, sizeof(allow));
    if (idx >= 0) {
        vfs_set_app_policy(installed_table[idx].signed_package, allow);
    } else {
        vfs_set_app_policy(0, "");
    }
    vfs_set_restricted(1);
    sidecar_path(name, ".idx", path, sizeof(path));
    if (vfs_read_file(path, buf, sizeof(buf) - 1U, &len) == 0) {
        buf[len] = '\0';
        size_t i = 0;
        char items[STORE_ARCHIVE_MAX][VFS_PATH_MAX];
        size_t count = 0;
        while (i < len && count < STORE_ARCHIVE_MAX) {
            size_t n = 0;
            while (i < len && buf[i] != '\n' && buf[i] != '\r') {
                if (n + 1U < VFS_PATH_MAX) {
                    items[count][n++] = buf[i];
                }
                i++;
            }
            items[count][n] = '\0';
            while (i < len && (buf[i] == '\n' || buf[i] == '\r')) {
                i++;
            }
            if (n > 0) {
                count++;
            }
        }
        for (size_t k = 0; k < count; k++) {
            if (!remove_path_allowed(items[k])) {
                continue;
            }
            if (vfs_delete_file(items[k]) != 0) {
                (void)vfs_rmdir(items[k], 0);
            }
        }
    }
    sidecar_path(name, ".dst", path, sizeof(path));
    if (vfs_read_file(path, buf, sizeof(buf) - 1U, &len) == 0) {
        buf[len] = '\0';
        if (remove_path_allowed(buf)) {
            (void)vfs_delete_file(buf);
        }
    }
    vfs_set_restricted(0);
    vfs_set_app_policy(0, "");
    package_path(name, path, sizeof(path));
    (void)vfs_delete_file(path);
    drop_sidecars(name);
}

static unsigned int store_app_local_version(void) {
    int idx = find_installed("store");
    if (idx >= 0) {
        return installed_table[idx].version;
    }
    return STORE_APP_VERSION;
}

static int update_store_app(unsigned int *out_version, int *out_changed) {
    unsigned int local = store_app_local_version();
    struct package_image image;
    if (download_package("store", &image) != 0) {
        return -1;
    }
    if (image.version <= local) {
        if (out_version != 0) {
            *out_version = local;
        }
        if (out_changed != 0) {
            *out_changed = 0;
        }
        return 0;
    }
    if (find_installed("store") >= 0) {
        drop_sidecars("store");
        if (write_installed("store", &image, 1) != 0) {
            return -1;
        }
    } else if (write_installed("store", &image, 0) != 0) {
        return -1;
    }
    if (out_version != 0) {
        *out_version = image.version;
    }
    if (out_changed != 0) {
        *out_changed = 1;
    }
    return 0;
}

static int update_one(const char *name, unsigned int *out_version, int *out_changed) {
    int idx = find_installed(name);
    if (idx < 0) {
        set_error("Package not installed.");
        return -1;
    }
    struct package_image image;
    if (download_package(name, &image) != 0) {
        return -1;
    }
    if (image.version <= installed_table[idx].version) {
        if (out_version != 0) {
            *out_version = installed_table[idx].version;
        }
        if (out_changed != 0) {
            *out_changed = 0;
        }
        return 0;
    }
    drop_sidecars(name);
    if (write_installed(name, &image, 1) != 0) {
        return -1;
    }
    if (out_version != 0) {
        *out_version = image.version;
    }
    if (out_changed != 0) {
        *out_changed = 1;
    }
    return 0;
}

int store_update(const char *name, unsigned int *out_version, int *out_changed) {
    spinlock_acquire(&store_lock);
    last_error[0] = '\0';
    if (!auth_is_admin()) {
        set_error("Administrator privilege required.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    auth_begin_bypass();
    if (load_registry() != 0) {
        auth_end_bypass();
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (name != 0 && name[0] != '\0') {
        int rc = 0;
        if (text_equal(name, "system")) {
            rc = update_system(out_version, out_changed);
        } else if (text_equal(name, "store")) {
            rc = update_store_app(out_version, out_changed);
        } else {
            rc = update_one(name, out_version, out_changed);
        }
        auth_end_bypass();
        do { __typeof__(rc) lock_rc = (rc); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    int changed_any = 0;
    unsigned int last_version = 0;
    unsigned int system_version = 0;
    int system_changed = 0;
    if (update_system(&system_version, &system_changed) != 0) {
        if (!text_equal(last_error, "Package not found.")) {
            auth_end_bypass();
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        last_error[0] = '\0';
        system_changed = 0;
    }
    if (system_changed) {
        changed_any = 1;
        last_version = system_version;
    }
    unsigned int store_version = 0;
    int store_changed = 0;
    if (update_store_app(&store_version, &store_changed) != 0) {
        if (!text_equal(last_error, "Package not found.")) {
            auth_end_bypass();
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        last_error[0] = '\0';
        store_changed = 0;
    }
    if (store_changed) {
        changed_any = 1;
        last_version = store_version;
    }
    if (installed_count == 0) {
        if (out_changed != 0) {
            *out_changed = changed_any;
        }
        if (out_version != 0) {
            *out_version = changed_any ? last_version : STORE_SYSTEM_VERSION;
        }
        auth_end_bypass();
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    size_t count = installed_count;
    char names[STORE_CATALOG_MAX][STORE_NAME_MAX];
    for (size_t i = 0; i < count; i++) {
        copy_text(names[i], installed_table[i].name, sizeof(names[i]));
    }
    for (size_t i = 0; i < count; i++) {
        unsigned int version = 0;
        int changed = 0;
        if (update_one(names[i], &version, &changed) != 0) {
            auth_end_bypass();
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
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
    auth_end_bypass();
    do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
}

int store_uninstall(const char *name) {
    spinlock_acquire(&store_lock);
    last_error[0] = '\0';
    if (!auth_is_admin()) {
        set_error("Administrator privilege required.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (load_registry() != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (!name_ok(name)) {
        set_error("Invalid package name.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (text_equal(name, "system")) {
        set_error("The system package cannot be uninstalled.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    int idx = find_installed(name);
    if (idx < 0) {
        set_error("Package not installed.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    auth_begin_bypass();
    remove_owned_files(name);
    remove_app_dir(name);
    for (size_t i = (size_t)idx; i + 1U < installed_count; i++) {
        installed_table[i] = installed_table[i + 1U];
    }
    installed_count--;
    if (save_registry() != 0) {
        auth_end_bypass();
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    int saved = save_app_registry();
    auth_end_bypass();
    do { __typeof__(saved) lock_rc = (saved); spinlock_release(&store_lock); return lock_rc; } while (0);
}

int store_set_unsigned_allowed(int allowed) {
    spinlock_acquire(&store_lock);
    if (!auth_is_admin()) {
        set_error("Administrator privilege required.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    unsigned_allowed = allowed ? 1 : 0;
    do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
}

int store_unsigned_allowed(void) {
    spinlock_acquire(&store_lock);
    do { __typeof__(unsigned_allowed) lock_rc = (unsigned_allowed); spinlock_release(&store_lock); return lock_rc; } while (0);
}

int store_set_unsigned_restrict(int enforced) {
    spinlock_acquire(&store_lock);
    if (!auth_is_admin()) {
        set_error("Administrator privilege required.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    vfs_set_unsigned_restrict(enforced);
    do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
}

int store_unsigned_restrict(void) {
    spinlock_acquire(&store_lock);
    do { __typeof__(vfs_unsigned_restrict()) lock_rc = (vfs_unsigned_restrict()); spinlock_release(&store_lock); return lock_rc; } while (0);
}

int store_set_signed_protect(int allowed) {
    spinlock_acquire(&store_lock);
    if (!auth_is_admin()) {
        set_error("Administrator privilege required.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    vfs_set_signed_protect(allowed);
    do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
}

int store_signed_protect(void) {
    spinlock_acquire(&store_lock);
    do { __typeof__(vfs_signed_protect()) lock_rc = (vfs_signed_protect()); spinlock_release(&store_lock); return lock_rc; } while (0);
}

static const char *next_word(const char *p, char *out, size_t cap) {
    while (*p == ' ') {
        p++;
    }
    size_t n = 0;
    while (*p != '\0' && *p != ' ') {
        if (n + 1U < cap) {
            out[n++] = *p;
        }
        p++;
    }
    out[n] = '\0';
    return p;
}

static void load_allow(const char *name, char *out, size_t cap) {
    out[0] = '\0';
    char path[40];
    sidecar_path(name, ".acl", path, sizeof(path));
    size_t len = 0;
    if (vfs_read_file(path, out, cap - 1U, &len) != 0) {
        out[0] = '\0';
        return;
    }
    out[len] = '\0';
}

static int begin_app(const char *name) {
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
    char allow[96];
    load_allow(name, allow, sizeof(allow));
    vfs_set_app_policy(installed_table[idx].signed_package, allow);
    vfs_set_restricted(1);
    return 0;
}

static void end_app(void) {
    vfs_set_restricted(0);
    vfs_set_app_policy(0, "");
}

static int deny_if_blocked(const char *path, int op) {
    if (!auth_check_file_access(auth_current_user(), path, op == VFS_OP_WRITE)) {
        set_error("Permission denied.");
        return -1;
    }
    if (!vfs_path_allowed(path, op)) {
        set_error("Protected path rejected.");
        return -1;
    }
    return 0;
}

static void append_out(char *out, size_t cap, size_t *pos, const char *text) {
    if (out == 0 || cap == 0 || pos == 0 || text == 0) {
        return;
    }
    size_t i = 0;
    while (text[i] != '\0' && *pos + 1U < cap) {
        out[(*pos)++] = text[i++];
    }
    out[*pos] = '\0';
}

static void append_out_uint(char *out, size_t cap, size_t *pos, unsigned int value) {
    char digits[12];
    size_t n = 0;
    if (value == 0) {
        append_out(out, cap, pos, "0");
        return;
    }
    while (value > 0 && n < sizeof(digits)) {
        digits[n++] = (char)('0' + (value % 10U));
        value /= 10U;
    }
    while (n > 0) {
        char one[2];
        one[0] = digits[--n];
        one[1] = '\0';
        append_out(out, cap, pos, one);
    }
}

int store_app_command(const char *args, char *out, size_t cap, size_t *out_len) {
    spinlock_acquire(&store_lock);
    last_error[0] = '\0';
    if (out_len != 0) {
        *out_len = 0;
    }
    char app[STORE_NAME_MAX];
    char op[16];
    char first[VFS_PATH_MAX];
    char second[VFS_PATH_MAX];
    const char *rest = next_word(args == 0 ? "" : args, app, sizeof(app));
    rest = next_word(rest, op, sizeof(op));
    rest = next_word(rest, first, sizeof(first));
    if (app[0] == '\0' || op[0] == '\0' || first[0] == '\0') {
        set_error("Usage: store exec <app> <read|write|append|stat|rm> <path>");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (begin_app(app) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    int rc = -1;
    if (text_equal(op, "read")) {
        if (deny_if_blocked(first, VFS_OP_READ) == 0) {
            size_t len = 0;
            if (out != 0 && cap > 0 && vfs_read_file(first, out, cap - 1U, &len) == 0) {
                out[len] = '\0';
                if (out_len != 0) {
                    *out_len = len;
                }
                rc = 0;
            } else {
                set_error("App file operation failed.");
            }
        }
    } else if (text_equal(op, "write") || text_equal(op, "append")) {
        while (*rest == ' ') {
            rest++;
        }
        if (deny_if_blocked(first, VFS_OP_WRITE) == 0) {
            size_t len = text_len(rest);
            int ok = text_equal(op, "write") ? vfs_write_file(first, rest, len) : vfs_append_file(first, rest, len);
            if (ok == 0) {
                rc = 0;
            } else {
                set_error("App file operation failed.");
            }
        }
    } else if (text_equal(op, "truncate")) {
        rest = next_word(rest, second, sizeof(second));
        unsigned int size = 0;
        if (parse_uint(second, &size) != 0) {
            set_error("Invalid truncate size.");
        } else if (deny_if_blocked(first, VFS_OP_WRITE) == 0) {
            if (vfs_truncate_file(first, size) == 0) {
                rc = 0;
            } else {
                set_error("App file operation failed.");
            }
        }
    } else if (text_equal(op, "remove") || text_equal(op, "rm")) {
        if (deny_if_blocked(first, VFS_OP_WRITE) == 0) {
            if (vfs_delete_file(first) == 0) {
                rc = 0;
            } else {
                set_error("App file operation failed.");
            }
        }
    } else if (text_equal(op, "stat")) {
        if (deny_if_blocked(first, VFS_OP_READ) == 0) {
            struct vfs_file_info info;
            if (vfs_stat(first, &info) == 0) {
                size_t pos = 0;
                if (out != 0 && cap > 0) {
                    out[0] = '\0';
                    append_out(out, cap, &pos, "name=");
                    append_out(out, cap, &pos, info.name);
                    append_out(out, cap, &pos, " type=");
                    append_out(out, cap, &pos, info.type == VFS_TYPE_DIR ? "dir" : "file");
                    append_out(out, cap, &pos, " size=");
                    append_out_uint(out, cap, &pos, info.size);
                }
                if (out_len != 0) {
                    *out_len = pos;
                }
                rc = 0;
            } else {
                set_error("App file operation failed.");
            }
        }
    } else if (text_equal(op, "rename") || text_equal(op, "copy")) {
        rest = next_word(rest, second, sizeof(second));
        int src_op = text_equal(op, "copy") ? VFS_OP_READ : VFS_OP_WRITE;
        if (second[0] == '\0') {
            set_error("App file operation failed.");
        } else if (deny_if_blocked(first, src_op) == 0 && deny_if_blocked(second, VFS_OP_WRITE) == 0) {
            int ok = text_equal(op, "copy") ? vfs_copy_file(first, second) : vfs_rename_file(first, second);
            if (ok == 0) {
                rc = 0;
            } else {
                set_error("App file operation failed.");
            }
        }
    } else if (text_equal(op, "mkdir")) {
        if (deny_if_blocked(first, VFS_OP_WRITE) == 0) {
            if (vfs_mkdir(first) == 0) {
                rc = 0;
            } else {
                set_error("App file operation failed.");
            }
        }
    } else if (text_equal(op, "rmdir")) {
        if (deny_if_blocked(first, VFS_OP_WRITE) == 0) {
            if (vfs_rmdir(first, 1) == 0) {
                rc = 0;
            } else {
                set_error("App file operation failed.");
            }
        }
    } else {
        set_error("Unknown app file operation.");
    }
    end_app();
    do { __typeof__(rc) lock_rc = (rc); spinlock_release(&store_lock); return lock_rc; } while (0);
}

void store_init(void) {
    spinlock_init(&store_lock);
    spinlock_acquire(&store_lock);
    session_active = 0;
    unsigned_allowed = 1;
    last_error[0] = '\0';
    vfs_set_unsigned_restrict(1);
    vfs_set_signed_protect(0);
    vfs_set_restricted(0);
    vfs_set_app_policy(0, "");
    if (vfs_is_mounted()) {
        auth_begin_bypass();
        ensure_store_app_dir();
        (void)load_app_registry();
        (void)save_app_registry();
        auth_end_bypass();
    }
    spinlock_release(&store_lock);
}

void store_normalize_path(const char *src, char *dst, size_t dst_cap) {
    if (dst == 0 || dst_cap == 0) {
        return;
    }
    if (vfs_normalize_path(src, dst, dst_cap) != 0) {
        dst[0] = '\0';
    }
}

int store_is_protected_path(const char *norm_path) {
    return vfs_path_protected(norm_path);
}

static int read_manifest_exec(const char *name, char *out, size_t cap) {
    out[0] = '\0';
    char dir[64];
    app_dir_path(name, dir, sizeof(dir));
    char path[96];
    size_t pos = 0;
    path[0] = '\0';
    append_text(path, sizeof(path), &pos, dir);
    append_text(path, sizeof(path), &pos, "/manifest.cfg");
    char buf[256];
    size_t len = 0;
    if (vfs_read_file(path, buf, sizeof(buf) - 1U, &len) != 0) {
        return -1;
    }
    buf[len] = '\0';
    size_t i = 0;
    while (i < len) {
        if ((i == 0 || buf[i - 1U] == '\n') && i + 5U <= len &&
            buf[i] == 'e' && buf[i + 1U] == 'x' && buf[i + 2U] == 'e' && buf[i + 3U] == 'c' && buf[i + 4U] == '=') {
            size_t n = 0;
            i += 5U;
            while (i < len && buf[i] != '\n' && buf[i] != '\r' && n + 1U < cap) {
                out[n++] = buf[i++];
            }
            out[n] = '\0';
            return n > 0 ? 0 : -1;
        }
        i++;
    }
    return -1;
}

int store_launch_registered_app(const char *app_name, const char *args) {
    spinlock_acquire(&store_lock);
    if (app_name == 0 || app_name[0] == '\0') {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (text_equal(app_name, "store")) {
        store_set_session_active(1);
        if (args != 0 && args[0] != '\0') {
            do { __typeof__(store_execute_command(args)) lock_rc = (store_execute_command(args)); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (load_registry() != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    int idx = find_installed(app_name);
    if (idx < 0 && !text_equal(app_name, "system")) {
        set_error("App not installed.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (!text_equal(app_name, "system")) {
        char manifest[96];
        size_t mpos = 0;
        manifest[0] = '\0';
        append_text(manifest, sizeof(manifest), &mpos, "/apps/");
        append_text(manifest, sizeof(manifest), &mpos, app_name);
        append_text(manifest, sizeof(manifest), &mpos, "/manifest.cfg");
        if (vfs_find_file(manifest, 0) == 0 &&
            !auth_check_file_access(auth_current_user(), manifest, 0)) {
            set_error("Permission denied.");
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
    }
    char exec_cmd[96];
    if (read_manifest_exec(app_name, exec_cmd, sizeof(exec_cmd)) == 0) {
        char full[128];
        size_t pos = 0;
        full[0] = '\0';
        append_text(full, sizeof(full), &pos, exec_cmd);
        if (args != 0 && args[0] != '\0') {
            append_text(full, sizeof(full), &pos, " ");
            append_text(full, sizeof(full), &pos, args);
        }
        {
            int launch_rc;
            spinlock_release(&store_lock);
            launch_rc = shell_execute_line(full);
            return launch_rc;
        }
    }
    store_emit_label("App ");
    store_emit_data(app_name);
    store_emit_label(" dir=");
    if (text_equal(app_name, "system")) {
        store_emit_data("/boot");
    } else {
        char dir[64];
        app_dir_path(app_name, dir, sizeof(dir));
        store_emit_data(dir);
    }
    store_emit_data("\n");
    do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
}

int store_is_session_active(void) {
    spinlock_acquire(&store_lock);
    do { __typeof__(session_active) lock_rc = (session_active); spinlock_release(&store_lock); return lock_rc; } while (0);
}

void store_set_session_active(int active) {
    spinlock_acquire(&store_lock);
    session_active = active ? 1 : 0;
    spinlock_release(&store_lock);
}

int store_check_path_access(const char *app_name, const char *path, int is_write) {
    spinlock_acquire(&store_lock);
    if (app_name == 0 || path == 0 || app_name[0] == '\0' || path[0] == '\0') {
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (!auth_check_file_access(auth_current_user(), path, is_write)) {
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (load_registry() != 0) {
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    int idx = find_installed(app_name);
    char allow[96];
    allow[0] = '\0';
    int signed_package = 0;
    if (idx >= 0) {
        signed_package = installed_table[idx].signed_package;
        load_allow(app_name, allow, sizeof(allow));
    } else if (text_equal(app_name, "store") || text_equal(app_name, "system")) {
        signed_package = 1;
    } else {
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    vfs_set_app_policy(signed_package, allow);
    int allowed = vfs_path_allowed(path, is_write ? VFS_OP_WRITE : VFS_OP_READ);
    vfs_set_app_policy(0, "");
    do { __typeof__(allowed) lock_rc = (allowed); spinlock_release(&store_lock); return lock_rc; } while (0);
}

static const char *next_store_token(const char *p, char *out, size_t cap) {
    if (p == 0) {
        out[0] = '\0';
        return "";
    }
    while (*p == ' ') {
        p++;
    }
    size_t n = 0;
    while (*p != '\0' && *p != ' ') {
        if (n + 1U < cap) {
            out[n++] = *p;
        }
        p++;
    }
    out[n] = '\0';
    return p;
}

static void store_emit_label(const char *s) {
    if (!shell_is_capturing()) {
        console_puts("\x1b[38;2;210;153;34m");
    }
    shell_emit_raw_puts(s);
    if (!shell_is_capturing()) {
        console_puts("\x1b[38;2;126;231;135m");
    }
}

static void store_emit_data(const char *s) {
    if (!shell_is_capturing()) {
        console_puts("\x1b[38;2;126;231;135m");
    }
    shell_emit_raw_puts(s);
}

static void store_emit_dec(unsigned int value) {
    if (!shell_is_capturing()) {
        console_puts("\x1b[38;2;126;231;135m");
    }
    shell_emit_raw_put_dec(value);
}

static void store_print_error(void) {
    store_emit_label("Store error: ");
    store_emit_data(store_last_error());
    store_emit_data("\n");
}

int store_execute_command(const char *args) {
    spinlock_acquire(&store_lock);
    char op[24];
    char name[32];
    const char *arg = args == 0 ? "" : args;
    while (*arg == ' ') {
        arg++;
    }
    if (arg[0] == 's' && arg[1] == 't' && arg[2] == 'o' && arg[3] == 'r' && arg[4] == 'e' &&
        (arg[5] == ' ' || arg[5] == '\0')) {
        arg += 5;
        while (*arg == ' ') {
            arg++;
        }
    }
    const char *rest = next_store_token(arg, op, sizeof(op));
    (void)next_store_token(rest, name, sizeof(name));
    if (op[0] == '\0') {
        store_emit_label("Usage: list|check|install|update|apply|uninstall|unsigned|policy|acl|exec\n");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (text_equal(op, "list")) {
        struct store_catalog_entry entries[STORE_CATALOG_MAX];
        size_t count = 0;
        if (store_list(entries, STORE_CATALOG_MAX, &count) != 0) {
            store_print_error();
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        store_emit_label("Catalog: ");
        store_emit_dec((unsigned int)count);
        store_emit_data("\n");
        for (size_t i = 0; i < count; i++) {
            store_emit_data("  ");
            store_emit_data(entries[i].name);
            store_emit_label(" version=");
            store_emit_dec(entries[i].version);
            store_emit_label(entries[i].signed_package ? " signed" : " unsigned");
            store_emit_label(" installed=");
            store_emit_dec((unsigned int)entries[i].installed);
            if (entries[i].installed) {
                store_emit_label(" local=");
                store_emit_dec(entries[i].installed_version);
                if (!text_equal(entries[i].name, "system")) {
                    char dir[64];
                    app_dir_path(entries[i].name, dir, sizeof(dir));
                    store_emit_label(" dir=");
                    store_emit_data(dir);
                }
            }
            if (entries[i].pending) {
                store_emit_label(" pending=");
                store_emit_dec(entries[i].pending_version);
            }
            if ((text_equal(entries[i].name, "system") || text_equal(entries[i].name, "store")) &&
                entries[i].version > entries[i].installed_version) {
                store_emit_label(" available=");
                store_emit_dec(entries[i].version);
            }
            store_emit_data("\n");
        }
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (text_equal(op, "check")) {
        struct store_system_status status;
        if (store_check(&status) != 0) {
            store_print_error();
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        store_emit_data("system");
        store_emit_label(" current=");
        store_emit_dec(status.current_version);
        store_emit_label(" available=");
        store_emit_dec(status.available_version);
        store_emit_label(" status=");
        store_emit_data(status.update_available ? "available" : "current");
        store_emit_data("\n");
        if (status.pending) {
            store_emit_label("pending=");
            store_emit_dec(status.pending_version);
            store_emit_label(" path=");
            store_emit_data(STORE_SYSTEM_STAGE_PATH);
            store_emit_label(" boot=");
            store_emit_data(STORE_SYSTEM_BOOT_PATH);
            store_emit_data("\n");
        }
        struct store_catalog_entry entries[STORE_CATALOG_MAX];
        size_t count = 0;
        if (store_list(entries, STORE_CATALOG_MAX, &count) != 0) {
            store_print_error();
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        unsigned int store_local = STORE_APP_VERSION;
        unsigned int store_available = STORE_APP_VERSION;
        int store_seen = 0;
        for (size_t i = 0; i < count; i++) {
            if (text_equal(entries[i].name, "store")) {
                store_local = entries[i].installed_version;
                store_available = entries[i].version;
                store_seen = 1;
            }
        }
        if (!store_seen) {
            store_local = store_app_local_version();
            store_available = store_local;
        }
        store_emit_data("store");
        store_emit_label(" current=");
        store_emit_dec(store_local);
        store_emit_label(" available=");
        store_emit_dec(store_available);
        store_emit_label(" status=");
        store_emit_data(store_available > store_local ? "available" : "current");
        store_emit_data("\n");
        for (size_t i = 0; i < count; i++) {
            if (text_equal(entries[i].name, "system") || text_equal(entries[i].name, "store")) {
                continue;
            }
            if (entries[i].installed && entries[i].version > entries[i].installed_version) {
                store_emit_data(entries[i].name);
                store_emit_label(" current=");
                store_emit_dec(entries[i].installed_version);
                store_emit_label(" available=");
                store_emit_dec(entries[i].version);
                store_emit_label(" status=");
                store_emit_data("available");
                store_emit_data("\n");
            }
        }
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (text_equal(op, "install")) {
        if (name[0] == '\0') {
            store_emit_label("Usage: install <app>\n");
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        unsigned int version = 0;
        int signed_package = 0;
        if (store_install(name, &version, &signed_package) != 0) {
            store_print_error();
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        store_emit_label("Installed ");
        store_emit_data(name);
        store_emit_label(" version=");
        store_emit_dec(version);
        store_emit_label(signed_package ? " signed" : " unsigned");
        store_emit_data("\n");
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (text_equal(op, "update")) {
        unsigned int version = 0;
        int changed = 0;
        if (store_update(name, &version, &changed) != 0) {
            store_print_error();
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        if (!changed) {
            if (text_equal(name, "system") || name[0] == '\0') {
                store_emit_label("System is up to date");
                store_emit_label(" version=");
                store_emit_dec(name[0] == '\0' ? store_system_version() : version);
                store_emit_data("\n");
                if (name[0] != '\0') {
                    do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
                }
            }
            store_emit_label("Already current");
            if (name[0] != '\0') {
                store_emit_data(" ");
                store_emit_data(name);
                store_emit_label(" version=");
                store_emit_dec(version);
            }
            store_emit_data("\n");
            do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        if (text_equal(name, "system")) {
            store_emit_label("Staged ");
            store_emit_data("system");
            store_emit_label(" version=");
            store_emit_dec(version);
            store_emit_label(" path=");
            store_emit_data(STORE_SYSTEM_STAGE_PATH);
            store_emit_label(" boot=");
            store_emit_data(STORE_SYSTEM_BOOT_PATH);
            store_emit_label(" pending=");
            store_emit_data("reboot");
            store_emit_data("\n");
            store_emit_label("Place ");
            store_emit_data(STORE_SYSTEM_BOOT_PATH);
            store_emit_label(" at ");
            store_emit_data(STORE_SYSTEM_LIMINE_PATH);
            store_emit_label(" before reboot");
            store_emit_data("\n");
            do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        store_emit_label("Updated ");
        if (name[0] != '\0') {
            store_emit_data(name);
            store_emit_label(" version=");
            store_emit_dec(version);
        } else {
            store_emit_data("packages");
        }
        store_emit_data("\n");
        if (name[0] == '\0') {
            unsigned int pending_version = 0;
            char pending_path[64];
            if (store_system_pending(&pending_version, pending_path, sizeof(pending_path)) &&
                pending_version > store_system_version()) {
                store_emit_label("Staged ");
                store_emit_data("system");
                store_emit_label(" version=");
                store_emit_dec(pending_version);
                store_emit_label(" path=");
                store_emit_data(pending_path);
                store_emit_label(" boot=");
                store_emit_data(STORE_SYSTEM_BOOT_PATH);
                store_emit_label(" pending=");
                store_emit_data("reboot");
                store_emit_data("\n");
                store_emit_label("Place ");
                store_emit_data(STORE_SYSTEM_BOOT_PATH);
                store_emit_label(" at ");
                store_emit_data(STORE_SYSTEM_LIMINE_PATH);
                store_emit_label(" before reboot");
                store_emit_data("\n");
            }
        }
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (text_equal(op, "apply")) {
        unsigned int version = 0;
        if (store_apply(&version) != 0) {
            store_print_error();
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        store_emit_label("Prepared ");
        store_emit_data("system");
        store_emit_label(" version=");
        store_emit_dec(version);
        store_emit_label(" path=");
        store_emit_data(STORE_SYSTEM_BOOT_PATH);
        store_emit_label(" source=");
        store_emit_data(STORE_SYSTEM_STAGE_PATH);
        store_emit_data("\n");
        store_emit_label("Place ");
        store_emit_data(STORE_SYSTEM_BOOT_PATH);
        store_emit_label(" at ");
        store_emit_data(STORE_SYSTEM_LIMINE_PATH);
        store_emit_label(" before reboot");
        store_emit_data("\n");
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (text_equal(op, "uninstall")) {
        if (name[0] == '\0') {
            store_emit_label("Usage: uninstall <app>\n");
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        if (store_uninstall(name) != 0) {
            store_print_error();
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        store_emit_label("Uninstalled ");
        store_emit_data(name);
        store_emit_data("\n");
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (text_equal(op, "unsigned")) {
        if (text_equal(name, "on")) {
            if (store_set_unsigned_allowed(1) != 0) {
                store_print_error();
                do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
            }
        } else if (text_equal(name, "off")) {
            if (store_set_unsigned_allowed(0) != 0) {
                store_print_error();
                do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
            }
        }
        store_emit_label("Unsigned packages: ");
        store_emit_data(store_unsigned_allowed() ? "allowed" : "blocked");
        store_emit_data("\n");
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (text_equal(op, "policy") || text_equal(op, "acl")) {
        char action[24];
        char value[16];
        const char *tail = next_store_token(rest, action, sizeof(action));
        (void)next_store_token(tail, value, sizeof(value));
        if (text_equal(action, "unsigned")) {
            if (text_equal(value, "on")) {
                if (store_set_unsigned_allowed(1) != 0) {
                    store_print_error();
                    do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
                }
            } else if (text_equal(value, "off")) {
                if (store_set_unsigned_allowed(0) != 0) {
                    store_print_error();
                    do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
                }
            }
        } else if (text_equal(action, "restrict")) {
            if (text_equal(value, "on")) {
                if (store_set_unsigned_restrict(1) != 0) {
                    store_print_error();
                    do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
                }
            } else if (text_equal(value, "off")) {
                if (store_set_unsigned_restrict(0) != 0) {
                    store_print_error();
                    do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
                }
            }
        } else if (text_equal(action, "signed")) {
            if (text_equal(value, "on")) {
                if (store_set_signed_protect(1) != 0) {
                    store_print_error();
                    do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
                }
            } else if (text_equal(value, "off")) {
                if (store_set_signed_protect(0) != 0) {
                    store_print_error();
                    do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
                }
            }
        } else if (action[0] != '\0') {
            store_emit_label("Usage: policy [unsigned|restrict|signed] [on|off]\n");
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        store_emit_label("Unsigned packages: ");
        store_emit_data(store_unsigned_allowed() ? "allowed" : "blocked");
        store_emit_data("\n");
        store_emit_label("Unsigned path restriction: ");
        store_emit_data(store_unsigned_restrict() ? "enforced" : "relaxed");
        store_emit_data("\n");
        store_emit_label("Signed protected access: ");
        store_emit_data(store_signed_protect() ? "permitted" : "blocked");
        store_emit_data("\n");
        store_emit_label("Protected paths: ");
        store_emit_dec((unsigned int)vfs_protected_count());
        store_emit_data("\n");
        for (size_t i = 0; i < vfs_protected_count(); i++) {
            store_emit_data("  ");
            store_emit_data(vfs_protected_name(i));
            store_emit_data("\n");
        }
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (text_equal(op, "exec")) {
        char out[STORE_PAYLOAD_MAX];
        size_t out_len = 0;
        if (store_app_command(rest, out, sizeof(out), &out_len) != 0) {
            store_print_error();
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        store_emit_label("App result: ");
        if (out_len > 0) {
            store_emit_data(out);
            if (out[out_len - 1U] != '\n') {
                store_emit_data("\n");
            }
        } else {
            store_emit_data("ok");
            store_emit_data("\n");
        }
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    store_emit_label("Usage: list|check|install|update|apply|uninstall|unsigned|policy|acl|exec\n");
    do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
}
