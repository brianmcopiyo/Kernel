#include "vfs_internal.h"

void build_entry_path(size_t idx, char *out, size_t cap) {
    const char *segments[VFS_MAX_ENTRIES];
    size_t depth = 0;
    size_t cur = idx;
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
    if (cap == 0) {
        return;
    }
    out[pos++] = '/';
    for (size_t i = depth; i > 0; i--) {
        const char *seg = segments[i - 1U];
        for (size_t j = 0; seg[j] != '\0' && pos + 1U < cap; j++) {
            out[pos++] = seg[j];
        }
        if (i > 1U && pos + 1U < cap) {
            out[pos++] = '/';
        }
    }
    if (pos < cap) {
        out[pos] = '\0';
    } else {
        out[cap - 1U] = '\0';
    }
}

int guard_tree_write(const char *path) {
    if (!access_restricted) {
        return 0;
    }
    if (guard_path(path, VFS_OP_WRITE) != 0) {
        return -1;
    }
    if (!mounted) {
        return 0;
    }
    size_t idx = 0;
    if (resolve_path_entry(path, VFS_TYPE_DIR, &idx) != 0 || idx >= active_sb.entry_count) {
        return 0;
    }
    for (size_t i = 0; i < active_sb.entry_count; i++) {
        size_t cur = i;
        size_t guard = 0;
        int inside = (i == idx) ? 1 : 0;
        while (!inside && cur < active_sb.entry_count && guard < VFS_MAX_ENTRIES) {
            if (active_sb.entries[cur].parent_index == 0xFFU) {
                break;
            }
            cur = active_sb.entries[cur].parent_index;
            if (cur == idx) {
                inside = 1;
            }
            guard++;
        }
        if (inside) {
            char child[VFS_PATH_MAX];
            build_entry_path(i, child, sizeof(child));
            if (vfs_path_protected(child) && !vfs_path_allowed(child, VFS_OP_WRITE)) {
                return -1;
            }
        }
    }
    return 0;
}
