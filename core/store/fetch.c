#include "internal.h"
#include "../shell.h"
#include "../../net/net.h"
#include "../../drivers/console/console.h"
#include "../auth.h"

int parse_server(uint8_t ip[4], uint16_t *port) {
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

int fetch_path(const char *path, char *out, size_t cap, size_t *out_len) {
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

int parse_catalog_line(const char *line, struct store_catalog_entry *entry) {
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

