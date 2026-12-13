#include "vfs_internal.h"

int str_eq(const char *a, const char *b) {
    while (*a != '\0' && *b != '\0') {
        if (*a != *b) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

size_t str_len_local(const char *s) {
    size_t n = 0;
    while (s[n] != '\0') {
        n++;
    }
    return n;
}

void copy_name_safe(char *dst, const char *src) {
    size_t i = 0;
    while (i + 1U < VFS_NAME_MAX && src[i] != '\0') {
        dst[i] = src[i];
        i++;
    }
    while (i < VFS_NAME_MAX) {
        dst[i] = '\0';
        i++;
    }
}

void copy_disk_entry(struct vfs_disk_entry *dst, const struct vfs_disk_entry *src) {
    copy_name_safe(dst->name, src->name);
    dst->start_sector = src->start_sector;
    dst->size_bytes = src->size_bytes;
    dst->entry_type = src->entry_type;
    dst->parent_index = src->parent_index;
    dst->entry_flags = src->entry_flags;
    dst->reserved = src->reserved;
}

uint8_t entry_type_of(const struct vfs_disk_entry *e) {
    return (e->entry_type == VFS_TYPE_DIR) ? VFS_TYPE_DIR : VFS_TYPE_FILE;
}

void rebuild_cwd_path(void) {
    if (current_dir_index == 0xFFU) {
        current_dir_path[0] = '/';
        current_dir_path[1] = '\0';
        return;
    }

    const char *segments[VFS_MAX_ENTRIES];
    size_t depth = 0;
    uint8_t cur = current_dir_index;
    size_t guard = 0;

    while (cur < active_sb.entry_count && guard < VFS_MAX_ENTRIES) {
        segments[depth++] = active_sb.entries[cur].name;
        if (active_sb.entries[cur].parent_index == 0xFFU) {
            break;
        }
        cur = active_sb.entries[cur].parent_index;
        guard++;
    }

    size_t pos = 0;
    current_dir_path[pos++] = '/';
    for (size_t i = depth; i > 0; i--) {
        const char *seg = segments[i - 1U];
        for (size_t j = 0; seg[j] != '\0' && pos + 1U < VFS_PATH_MAX; j++) {
            current_dir_path[pos++] = seg[j];
        }
        if (i > 1U && pos + 1U < VFS_PATH_MAX) {
            current_dir_path[pos++] = '/';
        }
    }
    current_dir_path[pos] = '\0';
}

int find_entry_in_dir(uint8_t dir_idx, const char *name, uint8_t required_type, size_t *out_idx) {
    if (name == 0 || *name == '\0') {
        return -1;
    }
    for (size_t i = 0; i < active_sb.entry_count; i++) {
        if (active_sb.entries[i].parent_index != dir_idx) {
            continue;
        }
        char entry_name[VFS_NAME_MAX];
        copy_name_safe(entry_name, active_sb.entries[i].name);
        if (str_eq(entry_name, name)) {
            uint8_t t = entry_type_of(&active_sb.entries[i]);
            if (required_type != 0 && t != required_type) {
                return -1;
            }
            if (out_idx != 0) {
                *out_idx = i;
            }
            return 0;
        }
    }
    return -1;
}

int resolve_path_entry(const char *path, uint8_t required_type, size_t *out_idx) {
    if (!mounted || path == 0 || *path == '\0') {
        return -1;
    }

    uint8_t dir_idx = (path[0] == '/') ? 0xFFU : current_dir_index;
    const char *p = (path[0] == '/') ? (path + 1) : path;

    while (*p == '/') {
        p++;
    }

    if (*p == '\0') {
        if (required_type == VFS_TYPE_DIR && dir_idx == 0xFFU) {
            if (out_idx != 0) {
                *out_idx = 0xFFU;
            }
            return 0;
        }
        return -1;
    }

    char component[VFS_NAME_MAX];
    while (*p != '\0') {
        size_t len = 0;
        while (*p != '\0' && *p != '/') {
            if (len + 1U < VFS_NAME_MAX) {
                component[len++] = *p;
            }
            p++;
        }
        component[len] = '\0';

        while (*p == '/') {
            p++;
        }

        int is_last = (*p == '\0') ? 1 : 0;
        if (str_eq(component, ".")) {
            if (is_last) {
                if (required_type == VFS_TYPE_FILE) {
                    return -1;
                }
                if (out_idx != 0) {
                    *out_idx = (size_t)dir_idx;
                }
                return 0;
            }
            continue;
        }
        if (str_eq(component, "..")) {
            if (dir_idx != 0xFFU && dir_idx < active_sb.entry_count) {
                dir_idx = active_sb.entries[dir_idx].parent_index;
            }
            if (is_last) {
                if (required_type == VFS_TYPE_FILE) {
                    return -1;
                }
                if (out_idx != 0) {
                    *out_idx = (size_t)dir_idx;
                }
                return 0;
            }
            continue;
        }

        size_t found = 0;
        uint8_t step_type = is_last ? required_type : VFS_TYPE_DIR;
        if (find_entry_in_dir(dir_idx, component, step_type, &found) != 0) {
            return -1;
        }

        if (is_last) {
            if (out_idx != 0) {
                *out_idx = found;
            }
            return 0;
        }
        dir_idx = (uint8_t)found;
    }

    return -1;
}

int resolve_parent_and_leaf(const char *path, uint8_t *out_parent_dir, char *out_leaf) {
    if (!mounted || path == 0 || *path == '\0' || out_parent_dir == 0 || out_leaf == 0) {
        return -1;
    }

    size_t total_len = str_len_local(path);
    while (total_len > 1U && path[total_len - 1U] == '/') {
        total_len--;
    }
    if (total_len == 0) {
        return -1;
    }

    size_t last_slash = total_len;
    for (size_t i = 0; i < total_len; i++) {
        if (path[i] == '/') {
            last_slash = i;
        }
    }

    uint8_t parent_dir = (path[0] == '/') ? 0xFFU : current_dir_index;
    if (last_slash != total_len) {
        if (last_slash == 0) {
            parent_dir = 0xFFU;
        } else {
            char parent_buf[VFS_PATH_MAX];
            size_t copy_len = (last_slash < VFS_PATH_MAX - 1U) ? last_slash : (VFS_PATH_MAX - 1U);
            for (size_t i = 0; i < copy_len; i++) {
                parent_buf[i] = path[i];
            }
            parent_buf[copy_len] = '\0';

            size_t parent_idx = 0;
            if (resolve_path_entry(parent_buf, VFS_TYPE_DIR, &parent_idx) != 0) {
                return -1;
            }
            parent_dir = (uint8_t)parent_idx;
        }
    }

    size_t leaf_start = (last_slash == total_len) ? 0 : (last_slash + 1U);
    size_t leaf_len = total_len - leaf_start;
    if (leaf_len == 0 || leaf_len >= VFS_NAME_MAX) {
        return -1;
    }

    for (size_t i = 0; i < leaf_len; i++) {
        out_leaf[i] = path[leaf_start + i];
    }
    out_leaf[leaf_len] = '\0';

    if (str_eq(out_leaf, ".") || str_eq(out_leaf, "..")) {
        return -1;
    }

    *out_parent_dir = parent_dir;
    return 0;
}
