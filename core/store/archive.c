#include "internal.h"
#include "../shell.h"
#include "../../net/net.h"
#include "../../drivers/console/console.h"
#include "../auth.h"

int field_value(const char *body, size_t len, const char *key, char *out, size_t cap) {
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

int payload_view(const char *body, size_t len, const char **out_payload, size_t *out_len) {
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

int path_starts(const char *text, const char *prefix) {
    size_t i = 0;
    while (prefix[i] != '\0') {
        if (text[i] != prefix[i]) {
            return 0;
        }
        i++;
    }
    return 1;
}

int reject_path(const char *path) {
    if (path == 0 || path[0] == '\0') {
        return 0;
    }
    if (!vfs_path_allowed(path, VFS_OP_WRITE)) {
        set_error("Package targets a protected path.");
        return -1;
    }
    return 0;
}

int scan_payload_paths(const char *payload, size_t len) {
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

int check_file_list(const char *files) {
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

int parse_archive(struct package_image *image) {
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

int validate_image(struct package_image *image) {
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

int download_package_ex(const char *name, struct package_image *image, int system_package);

int download_package(const char *name, struct package_image *image) {
    return download_package_ex(name, image, 0);
}

int download_package_ex(const char *name, struct package_image *image, int system_package) {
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
