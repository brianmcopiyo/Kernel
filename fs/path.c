#include "vfs_internal.h"

static const char *const protected_paths[] = {
    "/sys",
    "/boot",
    "/etc",
    "/kernel",
    "/aliases.cfg",
    "/packages.db",
    "/store",
    "/store/registry.db",
    "/apps/registry.db",
    "/etc/users.db",
    "/etc/perms.db",
    "/boot/kernel.elf",
    "/store/staging/kernel.elf",
    "/store/system.next",
    "/store/staging"
};

char path_lower(char c) {
    if (c >= 'A' && c <= 'Z') {
        return (char)(c + 32);
    }
    return c;
}

int vfs_normalize_path(const char *path, char *out, size_t cap) {
    if (path == 0 || out == 0 || cap < 2U) {
        return -1;
    }

    for (size_t c = 0; path[c] != '\0'; c++) {
        unsigned char ch = (unsigned char)path[c];
        if (ch < 32U) {
            return -1;
        }
    }

    char joined[VFS_PATH_MAX * 2U];
    size_t pos = 0;
    if (path[0] != '/' && path[0] != '\\') {
        const char *cwd = current_dir_path;
        for (size_t i = 0; cwd[i] != '\0' && pos + 1U < sizeof(joined); i++) {
            joined[pos++] = (cwd[i] == '\\') ? '/' : cwd[i];
        }
        if (pos == 0 || joined[pos - 1U] != '/') {
            if (pos + 1U < sizeof(joined)) {
                joined[pos++] = '/';
            }
        }
    }
    for (size_t i = 0; path[i] != '\0' && pos + 1U < sizeof(joined); i++) {
        joined[pos++] = (path[i] == '\\') ? '/' : path[i];
    }
    joined[pos] = '\0';

    char parts[16][VFS_NAME_MAX];
    size_t depth = 0;
    size_t i = 0;
    while (joined[i] != '\0') {
        while (joined[i] == '/') {
            i++;
        }
        if (joined[i] == '\0') {
            break;
        }
        char component[VFS_NAME_MAX];
        size_t n = 0;
        while (joined[i] != '\0' && joined[i] != '/') {
            if (n + 1U < VFS_NAME_MAX) {
                component[n++] = path_lower(joined[i]);
            }
            i++;
        }
        component[n] = '\0';
        if (component[0] == '.' && component[1] == '\0') {
            continue;
        }
        if (component[0] == '.' && component[1] == '.' && component[2] == '\0') {
            if (depth > 0) {
                depth--;
            }
            continue;
        }
        if (depth < 16U) {
            size_t k = 0;
            while (k + 1U < VFS_NAME_MAX && component[k] != '\0') {
                parts[depth][k] = component[k];
                k++;
            }
            parts[depth][k] = '\0';
            depth++;
        }
    }

    size_t out_pos = 0;
    out[out_pos++] = '/';
    for (size_t p = 0; p < depth; p++) {
        if (p > 0 && out_pos + 1U < cap) {
            out[out_pos++] = '/';
        }
        for (size_t k = 0; parts[p][k] != '\0' && out_pos + 1U < cap; k++) {
            out[out_pos++] = parts[p][k];
        }
    }
    out[out_pos] = '\0';
    return 0;
}

int path_equals_or_under(const char *path, const char *prefix) {
    size_t n = 0;
    while (prefix[n] != '\0') {
        if (path[n] != prefix[n]) {
            return 0;
        }
        n++;
    }
    return path[n] == '\0' || path[n] == '/';
}

int vfs_path_protected(const char *path) {
    char normalized[VFS_PATH_MAX];
    if (vfs_normalize_path(path, normalized, sizeof(normalized)) != 0) {
        return 1;
    }
    size_t count = sizeof(protected_paths) / sizeof(protected_paths[0]);
    for (size_t i = 0; i < count; i++) {
        if (path_equals_or_under(normalized, protected_paths[i])) {
            return 1;
        }
    }
    return 0;
}

size_t vfs_protected_count(void) {
    return sizeof(protected_paths) / sizeof(protected_paths[0]);
}

const char *vfs_protected_name(size_t index) {
    if (index >= vfs_protected_count()) {
        return "";
    }
    return protected_paths[index];
}

void vfs_set_restricted(int restricted) {
    access_restricted = restricted ? 1 : 0;
}

int vfs_restricted(void) {
    return access_restricted;
}

void vfs_set_app_policy(int signed_package, const char *allow_list) {
    app_signed = signed_package ? 1 : 0;
    size_t i = 0;
    if (allow_list != 0) {
        while (allow_list[i] != '\0' && i + 1U < sizeof(app_allow)) {
            app_allow[i] = allow_list[i];
            i++;
        }
    }
    app_allow[i] = '\0';
}

void vfs_set_unsigned_restrict(int enforced) {
    unsigned_restrict = enforced ? 1 : 0;
}

int vfs_unsigned_restrict(void) {
    return unsigned_restrict;
}

void vfs_set_signed_protect(int allowed) {
    signed_protect = allowed ? 1 : 0;
}

int vfs_signed_protect(void) {
    return signed_protect;
}

int allow_covers(const char *normalized) {
    size_t i = 0;
    while (app_allow[i] != '\0') {
        while (app_allow[i] == ' ' || app_allow[i] == ',') {
            i++;
        }
        if (app_allow[i] == '\0') {
            break;
        }
        char item[VFS_PATH_MAX];
        size_t n = 0;
        while (app_allow[i] != '\0' && app_allow[i] != ',') {
            if (n + 1U < sizeof(item)) {
                item[n++] = app_allow[i];
            }
            i++;
        }
        while (n > 0 && item[n - 1U] == ' ') {
            n--;
        }
        item[n] = '\0';
        char allowed[VFS_PATH_MAX];
        if (item[0] != '\0' && vfs_normalize_path(item, allowed, sizeof(allowed)) == 0) {
            if (path_equals_or_under(normalized, allowed)) {
                return 1;
            }
        }
    }
    return 0;
}

int vfs_path_allowed(const char *path, int op) {
    if (!vfs_path_protected(path)) {
        return 1;
    }
    char normalized[VFS_PATH_MAX];
    if (vfs_normalize_path(path, normalized, sizeof(normalized)) != 0) {
        return 0;
    }
    if (app_signed) {
        return signed_protect && allow_covers(normalized);
    }
    if (op == VFS_OP_READ && !unsigned_restrict) {
        return 1;
    }
    return 0;
}

int resolve_path_entry(const char *path, uint8_t required_type, size_t *out_idx);

int guard_path(const char *path, int op) {
    if (!access_restricted) {
        return 0;
    }
    if (path == 0 || path[0] == '\0') {
        return -1;
    }
    return vfs_path_allowed(path, op) ? 0 : -1;
}
