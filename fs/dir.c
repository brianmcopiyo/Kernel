#include "vfs_internal.h"

int vfs_mkdir(const char *name) {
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

    uint8_t parent_dir = 0xFFU;
    char leaf[VFS_NAME_MAX];
    if (resolve_parent_and_leaf(name, &parent_dir, leaf) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t existing_idx = 0;
    if (find_entry_in_dir(parent_dir, leaf, 0, &existing_idx) == 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (active_sb.entry_count >= VFS_MAX_ENTRIES) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t target_idx = active_sb.entry_count;
    copy_name_safe(active_sb.entries[target_idx].name, leaf);
    active_sb.entries[target_idx].start_sector = 0;
    active_sb.entries[target_idx].size_bytes = 0;
    active_sb.entries[target_idx].entry_type = VFS_TYPE_DIR;
    active_sb.entries[target_idx].parent_index = parent_dir;
    active_sb.entries[target_idx].entry_flags = 0;
    active_sb.entries[target_idx].reserved = 0;
    active_sb.entry_count++;

    int rc = persist_superblock();
    if (rc == 0) {
        auth_note_created(name);
    }
    do { __typeof__(rc) lock_rc = (rc); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}

int vfs_rmdir(const char *name, int recursive) {
    spinlock_acquire(&vfs_lock);
    if (!mounted || name == 0 || *name == '\0') {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (recursive) {
        if (guard_tree_write(name) != 0) {
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
        }
    } else if (guard_path(name, VFS_OP_WRITE) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (auth_guard_path(name, 1) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t idx = 0;
    if (resolve_path_entry(name, VFS_TYPE_DIR, &idx) != 0 || idx >= active_sb.entry_count) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    if (entry_type_of(&active_sb.entries[idx]) != VFS_TYPE_DIR) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (current_dir_is_inside(idx)) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    if (!recursive) {
        if (directory_has_children(idx)) {
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
        }
        int removed = remove_entry_at(idx);
        if (removed == 0) {
            auth_note_removed(name);
        }
        do { __typeof__(removed) lock_rc = (removed); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    for (;;) {
        if (resolve_path_entry(name, VFS_TYPE_DIR, &idx) != 0 || idx >= active_sb.entry_count) {
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
        }

        size_t victim = VFS_MAX_ENTRIES;
        for (size_t i = 0; i < active_sb.entry_count; i++) {
            if (entry_is_descendant(i, idx) && !directory_has_children(i)) {
                victim = i;
                break;
            }
        }
        if (victim == VFS_MAX_ENTRIES) {
            break;
        }
        if (remove_entry_at(victim) != 0) {
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
        }
    }

    if (resolve_path_entry(name, VFS_TYPE_DIR, &idx) != 0 || idx >= active_sb.entry_count) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    int rc = remove_entry_at(idx);
    if (rc == 0) {
        auth_note_removed(name);
    }
    do { __typeof__(rc) lock_rc = (rc); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}

int vfs_chdir(const char *path) {
    spinlock_acquire(&vfs_lock);
    if (!mounted || path == 0 || *path == '\0') {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t idx = 0;
    if (resolve_path_entry(path, VFS_TYPE_DIR, &idx) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (idx != 0xFFU) {
        if (idx >= active_sb.entry_count) {
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
        }
        if (entry_type_of(&active_sb.entries[idx]) != VFS_TYPE_DIR) {
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
        }
    }

    current_dir_index = (uint8_t)idx;
    rebuild_cwd_path();
    do { __typeof__(0) lock_rc = (0); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}

const char *vfs_getcwd(void) {
    const char *path;
    spinlock_acquire(&vfs_lock);
    path = current_dir_path;
    spinlock_release(&vfs_lock);
    return path;
}

int vfs_get_usage(struct vfs_usage_info *out_usage) {
    spinlock_acquire(&vfs_lock);
    if (!mounted || out_usage == 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    uint32_t allocated_sectors = 0;
    uint32_t total_file_bytes = 0;
    for (size_t i = 0; i < active_sb.entry_count; i++) {
        if (entry_type_of(&active_sb.entries[i]) == VFS_TYPE_DIR) {
            continue;
        }
        uint32_t entry_sectors = (active_sb.entries[i].size_bytes + (uint32_t)BLOCK_SECTOR_SIZE - 1U) /
                                 (uint32_t)BLOCK_SECTOR_SIZE;
        if (entry_sectors == 0) {
            entry_sectors = 1U;
        }
        allocated_sectors += entry_sectors;
        total_file_bytes += active_sb.entries[i].size_bytes;
    }

    out_usage->used_entries = active_sb.entry_count;
    out_usage->max_entries = VFS_MAX_ENTRIES;
    out_usage->allocated_sectors = allocated_sectors;
    out_usage->total_file_bytes = total_file_bytes;
    do { __typeof__(0) lock_rc = (0); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}
