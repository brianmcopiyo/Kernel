#include "internal.h"
#include "../auth.h"

uint32_t checksum_bytes(const char *data, size_t len) {
    uint32_t hash = 2166136261U;
    size_t i;
    for (i = 0; i < len; i++) {
        hash ^= (unsigned char)data[i];
        hash *= 16777619U;
    }
    return hash;
}

int checksum_valid(const char *data, size_t len) {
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

int persist_registry_file(const char *path, const char *data, size_t len) {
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
    {
        int attempt;
        for (attempt = 0; attempt < 2; attempt++) {
            if (vfs_write_file(path, packed, packed_len) != 0) {
                continue;
            }
            if (vfs_read_file(path, check, sizeof(check), &got) != 0 || got != packed_len) {
                continue;
            }
            size_t i;
            for (i = 0; i < packed_len; i++) {
                if (check[i] != packed[i]) {
                    break;
                }
            }
            if (i == packed_len && checksum_valid(check, got)) {
                return 0;
            }
        }
    }
    return -1;
}

int load_registry(void) {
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

int save_registry(void) {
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

int find_installed(const char *name) {
    for (size_t i = 0; i < installed_count; i++) {
        if (text_equal(installed_table[i].name, name)) {
            return (int)i;
        }
    }
    return -1;
}

void app_dir_path(const char *name, char *out, size_t cap) {
    size_t pos = 0;
    out[0] = '\0';
    append_text(out, cap, &pos, "/apps/");
    append_text(out, cap, &pos, name);
}

int ensure_app_dir(const char *dir) {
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

void ensure_store_app_dir(void) {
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

int write_app_dir(const char *name, const struct package_image *image) {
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

void remove_app_dir(const char *name) {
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

int app_path_ok(const char *name, const char *path) {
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

int load_app_registry(void) {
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

int save_app_registry(void) {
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

int write_installed(const char *name, const struct package_image *image, int replace) {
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

