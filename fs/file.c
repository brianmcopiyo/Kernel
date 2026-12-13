#include "vfs_internal.h"

int vfs_get_entry(size_t index, struct vfs_file_info *out_info) {
    spinlock_acquire(&vfs_lock);
    if (!mounted || out_info == 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t seen = 0;
    for (size_t i = 0; i < active_sb.entry_count; i++) {
        if (active_sb.entries[i].parent_index == current_dir_index) {
            if (seen == index) {
                fill_file_info(i, out_info);
                do { __typeof__(0) lock_rc = (0); spinlock_release(&vfs_lock); return lock_rc; } while (0);
            }
            seen++;
        }
    }
    do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}

int vfs_find_file(const char *name, struct vfs_file_info *out_info) {
    spinlock_acquire(&vfs_lock);
    if (!mounted || name == 0 || *name == '\0') {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t idx = 0;
    if (resolve_path_entry(name, 0, &idx) != 0 || idx >= active_sb.entry_count) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    if (out_info != 0) {
        fill_file_info(idx, out_info);
    }
    do { __typeof__(0) lock_rc = (0); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}

int vfs_stat(const char *name, struct vfs_file_info *out_info) {
    spinlock_acquire(&vfs_lock);
    if (guard_path(name, VFS_OP_READ) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (auth_guard_path(name, 0) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    do { __typeof__(vfs_find_file(name, out_info)) lock_rc = (vfs_find_file(name, out_info)); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}

int vfs_read_file(const char *name, void *buf, size_t max_len, size_t *out_read) {
    spinlock_acquire(&vfs_lock);
    if (!mounted || name == 0 || buf == 0 || max_len == 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (guard_path(name, VFS_OP_READ) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (auth_guard_path(name, 0) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t idx = 0;
    if (resolve_path_entry(name, VFS_TYPE_FILE, &idx) != 0 || idx >= active_sb.entry_count) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    do { __typeof__(read_entry_bytes(idx, (uint8_t *)buf, max_len, out_read)) lock_rc = (read_entry_bytes(idx, (uint8_t *)buf, max_len, out_read)); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}

int vfs_write_file(const char *name, const void *buf, size_t len) {
    spinlock_acquire(&vfs_lock);
    if (guard_path(name, VFS_OP_WRITE) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (auth_guard_path(name, 1) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    int existed = vfs_find_file(name, 0) == 0;
    int rc = write_file_bytes(name, buf, len, 0);
    if (rc == 0 && !existed) {
        auth_note_created(name);
    }
    do { __typeof__(rc) lock_rc = (rc); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}

int vfs_append_file(const char *name, const void *buf, size_t len) {
    spinlock_acquire(&vfs_lock);
    if (!mounted || name == 0 || *name == '\0' || (buf == 0 && len > 0)) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (guard_path(name, VFS_OP_WRITE) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (auth_guard_path(name, 1) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t idx = 0;
    if (resolve_path_entry(name, VFS_TYPE_FILE, &idx) != 0) {
        do { __typeof__(vfs_write_file(name, buf, len)) lock_rc = (vfs_write_file(name, buf, len)); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    struct vfs_file_info existing;
    fill_file_info(idx, &existing);

    if ((size_t)existing.size + len > VFS_MAX_FILE_BYTES) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    uint8_t combined[VFS_MAX_FILE_BYTES];
    size_t read_bytes = 0;
    if (existing.size > 0) {
        if (vfs_read_file(name, combined, (size_t)existing.size, &read_bytes) != 0) {
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
        }
    }

    const uint8_t *add_src = (const uint8_t *)buf;
    for (size_t i = 0; i < len; i++) {
        combined[read_bytes + i] = add_src[i];
    }

    do { __typeof__(vfs_write_file(name, combined, read_bytes + len)) lock_rc = (vfs_write_file(name, combined, read_bytes + len)); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}

int vfs_truncate_file(const char *name, size_t new_size) {
    spinlock_acquire(&vfs_lock);
    if (!mounted || name == 0 || *name == '\0' || new_size > VFS_MAX_FILE_BYTES) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (guard_path(name, VFS_OP_WRITE) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (auth_guard_path(name, 1) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t idx = 0;
    if (resolve_path_entry(name, VFS_TYPE_FILE, &idx) != 0 || idx >= active_sb.entry_count) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    struct vfs_file_info existing;
    fill_file_info(idx, &existing);

    uint8_t buffer[VFS_MAX_FILE_BYTES];
    for (size_t i = 0; i < VFS_MAX_FILE_BYTES; i++) {
        buffer[i] = 0;
    }

    size_t copy_len = (new_size < (size_t)existing.size) ? new_size : (size_t)existing.size;
    size_t read_bytes = 0;
    if (copy_len > 0) {
        if (vfs_read_file(name, buffer, copy_len, &read_bytes) != 0) {
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
        }
    }

    do { __typeof__(vfs_write_file(name, buffer, new_size)) lock_rc = (vfs_write_file(name, buffer, new_size)); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}

int vfs_delete_file(const char *name) {
    spinlock_acquire(&vfs_lock);
    if (!mounted || name == 0 || *name == '\0') {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (guard_path(name, VFS_OP_WRITE) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (auth_guard_path(name, 1) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t found_idx = 0;
    if (resolve_path_entry(name, VFS_TYPE_FILE, &found_idx) != 0 || found_idx >= active_sb.entry_count) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    int rc = remove_entry_at(found_idx);
    if (rc == 0) {
        auth_note_removed(name);
    }
    do { __typeof__(rc) lock_rc = (rc); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}

int vfs_copy_file(const char *src_path, const char *dst_path) {
    spinlock_acquire(&vfs_lock);
    if (!mounted || src_path == 0 || dst_path == 0 || *src_path == '\0' || *dst_path == '\0') {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (guard_path(src_path, VFS_OP_READ) != 0 || guard_path(dst_path, VFS_OP_WRITE) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (auth_guard_path(src_path, 0) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t src_idx = 0;
    if (resolve_path_entry(src_path, VFS_TYPE_FILE, &src_idx) != 0 || src_idx >= active_sb.entry_count) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    char target_path[VFS_PATH_MAX];
    if (resolve_destination_path(src_path, dst_path, target_path, VFS_PATH_MAX) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (guard_path(target_path, VFS_OP_WRITE) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (auth_guard_path(target_path, 1) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t dst_idx = 0;
    if (resolve_path_entry(target_path, VFS_TYPE_FILE, &dst_idx) == 0 && dst_idx == src_idx) {
        do { __typeof__(0) lock_rc = (0); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    int dst_existed = vfs_find_file(target_path, 0) == 0;

    size_t read_bytes = 0;
    uint8_t flags = active_sb.entries[src_idx].entry_flags;
    if (active_sb.entries[src_idx].size_bytes > 0) {
        if (read_entry_bytes(src_idx, transfer_buffer, VFS_MAX_FILE_BYTES, &read_bytes) != 0) {
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
        }
    }

    int rc = write_file_bytes(target_path, transfer_buffer, read_bytes, flags);
    if (rc == 0 && !dst_existed) {
        auth_note_created(target_path);
    }
    do { __typeof__(rc) lock_rc = (rc); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}

int vfs_rename_file(const char *old_path, const char *new_path) {
    spinlock_acquire(&vfs_lock);
    if (!mounted || old_path == 0 || new_path == 0 || *old_path == '\0' || *new_path == '\0') {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (guard_tree_write(old_path) != 0 || guard_path(new_path, VFS_OP_WRITE) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (auth_guard_path(old_path, 1) != 0 || auth_guard_path(new_path, 1) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t src_idx = 0;
    if (resolve_path_entry(old_path, 0, &src_idx) != 0 || src_idx >= active_sb.entry_count) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    uint8_t dest_parent = 0xFFU;
    char dest_leaf[VFS_NAME_MAX];
    size_t dest_dir_idx = 0;
    if (resolve_path_entry(new_path, VFS_TYPE_DIR, &dest_dir_idx) == 0 &&
        (dest_dir_idx == 0xFFU ||
         (dest_dir_idx < active_sb.entry_count &&
          entry_type_of(&active_sb.entries[dest_dir_idx]) == VFS_TYPE_DIR))) {
        dest_parent = (uint8_t)dest_dir_idx;
        copy_name_safe(dest_leaf, active_sb.entries[src_idx].name);
    } else if (resolve_parent_and_leaf(new_path, &dest_parent, dest_leaf) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    if (entry_type_of(&active_sb.entries[src_idx]) == VFS_TYPE_DIR) {
        if (dest_parent == (uint8_t)src_idx || directory_is_within(dest_parent, src_idx)) {
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
        }
    }

    size_t existing_idx = 0;
    if (find_entry_in_dir(dest_parent, dest_leaf, 0, &existing_idx) == 0) {
        if (existing_idx == src_idx) {
            do { __typeof__(0) lock_rc = (0); spinlock_release(&vfs_lock); return lock_rc; } while (0);
        }
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    copy_name_safe(active_sb.entries[src_idx].name, dest_leaf);
    active_sb.entries[src_idx].parent_index = dest_parent;
    if (entry_type_of(&active_sb.entries[src_idx]) == VFS_TYPE_DIR) {
        refresh_subtree_parents(src_idx);
    }
    rebuild_cwd_path();
    do { __typeof__(persist_superblock()) lock_rc = (persist_superblock()); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}

int vfs_compress_file(const char *src_path, const char *dst_path, size_t *out_compressed_size) {
    spinlock_acquire(&vfs_lock);
    if (!mounted || src_path == 0 || dst_path == 0 || *src_path == '\0' || *dst_path == '\0') {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (auth_guard_path(src_path, 0) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t src_idx = 0;
    if (resolve_path_entry(src_path, VFS_TYPE_FILE, &src_idx) != 0 || src_idx >= active_sb.entry_count) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if ((active_sb.entries[src_idx].entry_flags & VFS_FLAG_COMPRESSED) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t read_bytes = 0;
    if (active_sb.entries[src_idx].size_bytes > 0) {
        if (read_entry_bytes(src_idx, transfer_buffer, VFS_MAX_FILE_BYTES, &read_bytes) != 0) {
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
        }
    }

    size_t compressed_len = 0;
    if (rle_compress(transfer_buffer, read_bytes, compress_buffer, sizeof(compress_buffer), &compressed_len) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (compressed_len > VFS_MAX_FILE_BYTES) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    char target_path[VFS_PATH_MAX];
    if (resolve_destination_path(src_path, dst_path, target_path, VFS_PATH_MAX) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (auth_guard_path(target_path, 1) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    int dst_existed = vfs_find_file(target_path, 0) == 0;

    if (write_file_bytes(target_path, compress_buffer, compressed_len, VFS_FLAG_COMPRESSED) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (!dst_existed) {
        auth_note_created(target_path);
    }

    if (out_compressed_size != 0) {
        *out_compressed_size = compressed_len;
    }
    do { __typeof__(0) lock_rc = (0); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}

int vfs_decompress_file(const char *src_path, const char *dst_path, size_t *out_decompressed_size) {
    spinlock_acquire(&vfs_lock);
    if (!mounted || src_path == 0 || dst_path == 0 || *src_path == '\0' || *dst_path == '\0') {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (auth_guard_path(src_path, 0) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t src_idx = 0;
    if (resolve_path_entry(src_path, VFS_TYPE_FILE, &src_idx) != 0 || src_idx >= active_sb.entry_count) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if ((active_sb.entries[src_idx].entry_flags & VFS_FLAG_COMPRESSED) == 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t read_bytes = 0;
    if (active_sb.entries[src_idx].size_bytes > 0) {
        if (read_entry_bytes(src_idx, transfer_buffer, VFS_MAX_FILE_BYTES, &read_bytes) != 0) {
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
        }
    }

    size_t decompressed_len = 0;
    if (rle_decompress(transfer_buffer, read_bytes, decompress_buffer, VFS_MAX_FILE_BYTES, &decompressed_len) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    char target_path[VFS_PATH_MAX];
    if (resolve_destination_path(src_path, dst_path, target_path, VFS_PATH_MAX) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (auth_guard_path(target_path, 1) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    int dst_existed = vfs_find_file(target_path, 0) == 0;

    if (write_file_bytes(target_path, decompress_buffer, decompressed_len, 0) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (!dst_existed) {
        auth_note_created(target_path);
    }

    if (out_decompressed_size != 0) {
        *out_decompressed_size = decompressed_len;
    }
    do { __typeof__(0) lock_rc = (0); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}
