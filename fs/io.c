#include "vfs_internal.h"

int persist_superblock(void) {
    size_t sb_sectors = (sizeof(struct vfs_superblock) + BLOCK_SECTOR_SIZE - 1U) / BLOCK_SECTOR_SIZE;
    uint8_t raw_buf[BLOCK_SECTOR_SIZE * 8U];
    if (sb_sectors == 0 || sb_sectors > 8U) {
        return -1;
    }

    for (size_t i = 0; i < sizeof(raw_buf); i++) {
        raw_buf[i] = 0;
    }

    const uint8_t *src = (const uint8_t *)&active_sb;
    for (size_t i = 0; i < sizeof(struct vfs_superblock); i++) {
        raw_buf[i] = src[i];
    }

    return block_write_sectors(mounted_block_index, VFS_SUPERBLOCK_LBA, (uint32_t)sb_sectors, raw_buf);
}

uint32_t allocate_sectors_for_file(size_t existing_idx, size_t byte_len) {
    uint32_t needed_sectors = (uint32_t)((byte_len + BLOCK_SECTOR_SIZE - 1U) / BLOCK_SECTOR_SIZE);
    if (needed_sectors == 0) {
        needed_sectors = 1U;
    }

    uint32_t candidate = VFS_DATA_START_LBA;
    for (size_t i = 0; i < active_sb.entry_count; i++) {
        if (i == existing_idx || entry_type_of(&active_sb.entries[i]) == VFS_TYPE_DIR) {
            continue;
        }
        uint32_t entry_sectors = (active_sb.entries[i].size_bytes + (uint32_t)BLOCK_SECTOR_SIZE - 1U) /
                                 (uint32_t)BLOCK_SECTOR_SIZE;
        if (entry_sectors == 0) {
            entry_sectors = 1U;
        }
        if (entry_sectors > 0xFFFFFFFFU - active_sb.entries[i].start_sector) {
            continue;
        }
        {
            uint32_t entry_end = active_sb.entries[i].start_sector + entry_sectors;
            if (entry_end > candidate) {
                candidate = entry_end;
            }
        }
    }

    return candidate;
}

void fill_file_info(size_t idx, struct vfs_file_info *out_info) {
    copy_name_safe(out_info->name, active_sb.entries[idx].name);
    out_info->size = active_sb.entries[idx].size_bytes;
    out_info->start_sector = active_sb.entries[idx].start_sector;
    out_info->type = entry_type_of(&active_sb.entries[idx]);
    out_info->flags = active_sb.entries[idx].entry_flags;
}

int read_entry_bytes(size_t idx, uint8_t *buf, size_t max_len, size_t *out_read) {
    if (idx >= active_sb.entry_count || buf == 0) {
        return -1;
    }
    if (entry_type_of(&active_sb.entries[idx]) != VFS_TYPE_FILE) {
        return -1;
    }

    size_t to_copy = active_sb.entries[idx].size_bytes;
    if (to_copy > max_len) {
        to_copy = max_len;
    }

    uint8_t sector_buf[BLOCK_SECTOR_SIZE];
    size_t copied = 0;
    uint32_t cur_sector = active_sb.entries[idx].start_sector;

    while (copied < to_copy) {
        if (block_read_sectors(mounted_block_index, cur_sector, 1U, sector_buf) != 0) {
            return -1;
        }
        size_t chunk = to_copy - copied;
        if (chunk > (size_t)BLOCK_SECTOR_SIZE) {
            chunk = (size_t)BLOCK_SECTOR_SIZE;
        }
        for (size_t i = 0; i < chunk; i++) {
            buf[copied + i] = sector_buf[i];
        }
        copied += chunk;
        cur_sector++;
    }

    if (out_read != 0) {
        *out_read = copied;
    }
    return 0;
}

int write_file_bytes(const char *name, const void *buf, size_t len, uint8_t flags) {
    if (!mounted || name == 0 || *name == '\0' || (buf == 0 && len > 0) || len > VFS_MAX_FILE_BYTES) {
        return -1;
    }

    uint8_t parent_dir = 0xFFU;
    char leaf[VFS_NAME_MAX];
    if (resolve_parent_and_leaf(name, &parent_dir, leaf) != 0) {
        return -1;
    }

    size_t target_idx = VFS_MAX_ENTRIES;
    size_t existing_idx = 0;
    if (find_entry_in_dir(parent_dir, leaf, 0, &existing_idx) == 0) {
        if (entry_type_of(&active_sb.entries[existing_idx]) == VFS_TYPE_DIR) {
            return -1;
        }
        target_idx = existing_idx;
    } else {
        if (active_sb.entry_count >= VFS_MAX_ENTRIES) {
            return -1;
        }
        target_idx = active_sb.entry_count;
    }

    uint32_t start_sector = allocate_sectors_for_file(target_idx, len);
    const uint8_t *src = (const uint8_t *)buf;
    size_t written = 0;
    uint32_t cur_sector = start_sector;
    struct vfs_disk_entry saved_entry;
    uint32_t saved_count = active_sb.entry_count;
    int is_new = (target_idx == active_sb.entry_count) ? 1 : 0;

    if (!is_new) {
        copy_disk_entry(&saved_entry, &active_sb.entries[target_idx]);
    }

    do {
        uint8_t sector_buf[BLOCK_SECTOR_SIZE];
        for (size_t i = 0; i < BLOCK_SECTOR_SIZE; i++) {
            sector_buf[i] = 0;
        }
        size_t chunk = 0;
        if (len > written) {
            chunk = len - written;
            if (chunk > (size_t)BLOCK_SECTOR_SIZE) {
                chunk = (size_t)BLOCK_SECTOR_SIZE;
            }
            for (size_t i = 0; i < chunk; i++) {
                sector_buf[i] = src[written + i];
            }
        }
        if (block_write_sectors(mounted_block_index, cur_sector, 1U, sector_buf) != 0) {
            return -1;
        }
        written += chunk;
        cur_sector++;
    } while (written < len);

    copy_name_safe(active_sb.entries[target_idx].name, leaf);
    active_sb.entries[target_idx].start_sector = start_sector;
    active_sb.entries[target_idx].size_bytes = (uint32_t)len;
    active_sb.entries[target_idx].entry_type = VFS_TYPE_FILE;
    active_sb.entries[target_idx].parent_index = parent_dir;
    active_sb.entries[target_idx].entry_flags = flags;
    active_sb.entries[target_idx].reserved = 0;

    if (is_new) {
        active_sb.entry_count++;
    }

    if (persist_superblock() != 0) {
        if (is_new) {
            active_sb.entry_count = saved_count;
            active_sb.entries[target_idx].name[0] = '\0';
            active_sb.entries[target_idx].start_sector = 0;
            active_sb.entries[target_idx].size_bytes = 0;
            active_sb.entries[target_idx].entry_type = 0;
            active_sb.entries[target_idx].parent_index = 0;
            active_sb.entries[target_idx].entry_flags = 0;
            active_sb.entries[target_idx].reserved = 0;
        } else {
            copy_disk_entry(&active_sb.entries[target_idx], &saved_entry);
        }
        return -1;
    }
    return 0;
}

int remove_entry_at(size_t found_idx) {
    if (found_idx >= active_sb.entry_count) {
        return -1;
    }

    uint8_t removed_parent = active_sb.entries[found_idx].parent_index;

    for (size_t i = found_idx; i + 1U < active_sb.entry_count; i++) {
        copy_disk_entry(&active_sb.entries[i], &active_sb.entries[i + 1U]);
    }

    active_sb.entry_count--;

    for (size_t i = 0; i < active_sb.entry_count; i++) {
        uint8_t parent = active_sb.entries[i].parent_index;
        if (parent != 0xFFU && parent > (uint8_t)found_idx) {
            active_sb.entries[i].parent_index = (uint8_t)(parent - 1U);
        } else if (parent == (uint8_t)found_idx) {
            active_sb.entries[i].parent_index = removed_parent;
        }
    }

    if (current_dir_index == (uint8_t)found_idx) {
        current_dir_index = removed_parent;
    } else if (current_dir_index != 0xFFU && current_dir_index > (uint8_t)found_idx) {
        current_dir_index = (uint8_t)(current_dir_index - 1U);
    }

    for (size_t i = 0; i < VFS_NAME_MAX; i++) {
        active_sb.entries[active_sb.entry_count].name[i] = '\0';
    }
    active_sb.entries[active_sb.entry_count].start_sector = 0;
    active_sb.entries[active_sb.entry_count].size_bytes = 0;
    active_sb.entries[active_sb.entry_count].entry_type = 0;
    active_sb.entries[active_sb.entry_count].parent_index = 0;
    active_sb.entries[active_sb.entry_count].entry_flags = 0;
    active_sb.entries[active_sb.entry_count].reserved = 0;

    rebuild_cwd_path();
    return persist_superblock();
}
