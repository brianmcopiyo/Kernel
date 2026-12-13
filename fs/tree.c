#include "vfs_internal.h"

int directory_is_within(uint8_t dir_idx, size_t ancestor_idx) {
    uint8_t cur = dir_idx;
    size_t guard = 0;
    while (cur != 0xFFU && cur < active_sb.entry_count && guard < VFS_MAX_ENTRIES) {
        if ((size_t)cur == ancestor_idx) {
            return 1;
        }
        cur = active_sb.entries[cur].parent_index;
        guard++;
    }
    return 0;
}

int entry_is_descendant(size_t idx, size_t ancestor_idx) {
    if (idx >= active_sb.entry_count) {
        return 0;
    }
    uint8_t cur = active_sb.entries[idx].parent_index;
    size_t guard = 0;
    while (cur != 0xFFU && cur < active_sb.entry_count && guard < VFS_MAX_ENTRIES) {
        if ((size_t)cur == ancestor_idx) {
            return 1;
        }
        cur = active_sb.entries[cur].parent_index;
        guard++;
    }
    return 0;
}

int directory_has_children(size_t idx) {
    for (size_t i = 0; i < active_sb.entry_count; i++) {
        if (active_sb.entries[i].parent_index == (uint8_t)idx) {
            return 1;
        }
    }
    return 0;
}

int current_dir_is_inside(size_t dir_idx) {
    if (current_dir_index == 0xFFU) {
        return 0;
    }
    if ((size_t)current_dir_index == dir_idx) {
        return 1;
    }
    return entry_is_descendant((size_t)current_dir_index, dir_idx);
}

void refresh_subtree_parents(size_t dir_idx) {
    for (size_t i = 0; i < active_sb.entry_count; i++) {
        if (active_sb.entries[i].parent_index == (uint8_t)dir_idx) {
            active_sb.entries[i].parent_index = (uint8_t)dir_idx;
        }
    }
}

int resolve_destination_path(const char *src_path, const char *dst_path, char *out_path, size_t out_size) {
    if (src_path == 0 || dst_path == 0 || out_path == 0 || out_size == 0) {
        return -1;
    }

    size_t dst_idx = 0;
    if (resolve_path_entry(dst_path, VFS_TYPE_DIR, &dst_idx) == 0 &&
        (dst_idx == 0xFFU ||
         (dst_idx < active_sb.entry_count &&
          entry_type_of(&active_sb.entries[dst_idx]) == VFS_TYPE_DIR))) {
        uint8_t parent_dir = 0xFFU;
        char leaf[VFS_NAME_MAX];
        if (resolve_parent_and_leaf(src_path, &parent_dir, leaf) != 0) {
            return -1;
        }

        size_t pos = 0;
        for (size_t i = 0; dst_path[i] != '\0' && pos + 1U < out_size; i++) {
            out_path[pos++] = dst_path[i];
        }
        if (pos > 0 && out_path[pos - 1U] != '/' && pos + 1U < out_size) {
            out_path[pos++] = '/';
        }
        for (size_t i = 0; leaf[i] != '\0' && pos + 1U < out_size; i++) {
            out_path[pos++] = leaf[i];
        }
        out_path[pos] = '\0';
        return 0;
    }

    size_t n = 0;
    while (dst_path[n] != '\0' && n + 1U < out_size) {
        out_path[n] = dst_path[n];
        n++;
    }
    out_path[n] = '\0';
    return 0;
}
