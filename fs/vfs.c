#include "vfs.h"
#include "../block/block.h"

#define VFS_SUPERBLOCK_LBA 1ULL
#define VFS_DATA_START_LBA 8U
#define VFS_MAX_FILE_BYTES 4096U

struct __attribute__((packed)) vfs_disk_entry {
    char name[VFS_NAME_MAX];
    uint32_t start_sector;
    uint32_t size_bytes;
    uint8_t entry_type;
    uint8_t parent_index;
    uint8_t reserved[2];
};

struct __attribute__((packed)) vfs_superblock {
    uint32_t magic;
    uint32_t version;
    uint32_t entry_count;
    uint32_t reserved;
    struct vfs_disk_entry entries[VFS_MAX_ENTRIES];
};

static int mounted = 0;
static size_t mounted_block_index = 0;
static struct vfs_superblock active_sb;
static uint8_t current_dir_index = 0xFFU;
static char current_dir_path[VFS_PATH_MAX] = "/";

static int str_eq(const char *a, const char *b) {
    while (*a != '\0' && *b != '\0') {
        if (*a != *b) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static size_t str_len_local(const char *s) {
    size_t n = 0;
    while (s[n] != '\0') {
        n++;
    }
    return n;
}

static void copy_name_safe(char *dst, const char *src) {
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

static void copy_disk_entry(struct vfs_disk_entry *dst, const struct vfs_disk_entry *src) {
    copy_name_safe(dst->name, src->name);
    dst->start_sector = src->start_sector;
    dst->size_bytes = src->size_bytes;
    dst->entry_type = src->entry_type;
    dst->parent_index = src->parent_index;
    dst->reserved[0] = src->reserved[0];
    dst->reserved[1] = src->reserved[1];
}

static uint8_t entry_type_of(const struct vfs_disk_entry *e) {
    return (e->entry_type == VFS_TYPE_DIR) ? VFS_TYPE_DIR : VFS_TYPE_FILE;
}

static void rebuild_cwd_path(void) {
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

static int find_entry_in_dir(uint8_t dir_idx, const char *name, uint8_t required_type, size_t *out_idx) {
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

static int resolve_path_entry(const char *path, uint8_t required_type, size_t *out_idx) {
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

static int resolve_parent_and_leaf(const char *path, uint8_t *out_parent_dir, char *out_leaf) {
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

static int persist_superblock(void) {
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

static uint32_t allocate_sectors_for_file(size_t existing_idx, size_t byte_len) {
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
        uint32_t entry_end = active_sb.entries[i].start_sector + entry_sectors;
        if (entry_end > candidate) {
            candidate = entry_end;
        }
    }

    return candidate;
}

static void fill_file_info(size_t idx, struct vfs_file_info *out_info) {
    copy_name_safe(out_info->name, active_sb.entries[idx].name);
    out_info->size = active_sb.entries[idx].size_bytes;
    out_info->start_sector = active_sb.entries[idx].start_sector;
    out_info->type = entry_type_of(&active_sb.entries[idx]);
}

static int remove_entry_at(size_t found_idx) {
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
    active_sb.entries[active_sb.entry_count].reserved[0] = 0;
    active_sb.entries[active_sb.entry_count].reserved[1] = 0;

    rebuild_cwd_path();
    return persist_superblock();
}

int vfs_mount_block(size_t block_index) {
    mounted = 0;
    current_dir_index = 0xFFU;
    rebuild_cwd_path();

    if (block_index >= block_get_count()) {
        return -1;
    }

    size_t sb_sectors = (sizeof(struct vfs_superblock) + BLOCK_SECTOR_SIZE - 1U) / BLOCK_SECTOR_SIZE;
    uint8_t raw_buf[BLOCK_SECTOR_SIZE * 8U];
    if (sb_sectors == 0 || sb_sectors > 8U) {
        return -1;
    }

    if (block_read_sectors(block_index, VFS_SUPERBLOCK_LBA, (uint32_t)sb_sectors, raw_buf) != 0) {
        return -1;
    }

    const uint8_t *src = raw_buf;
    uint8_t *dst = (uint8_t *)&active_sb;
    for (size_t i = 0; i < sizeof(struct vfs_superblock); i++) {
        dst[i] = src[i];
    }

    if (active_sb.magic != VFS_MAGIC || active_sb.entry_count > VFS_MAX_ENTRIES) {
        return -1;
    }

    mounted_block_index = block_index;
    mounted = 1;
    return 0;
}

int vfs_is_mounted(void) {
    return mounted;
}

size_t vfs_entry_count(void) {
    if (!mounted) {
        return 0;
    }
    size_t count = 0;
    for (size_t i = 0; i < active_sb.entry_count; i++) {
        if (active_sb.entries[i].parent_index == current_dir_index) {
            count++;
        }
    }
    return count;
}

int vfs_get_entry(size_t index, struct vfs_file_info *out_info) {
    if (!mounted || out_info == 0) {
        return -1;
    }

    size_t seen = 0;
    for (size_t i = 0; i < active_sb.entry_count; i++) {
        if (active_sb.entries[i].parent_index == current_dir_index) {
            if (seen == index) {
                fill_file_info(i, out_info);
                return 0;
            }
            seen++;
        }
    }
    return -1;
}

int vfs_find_file(const char *name, struct vfs_file_info *out_info) {
    if (!mounted || name == 0 || *name == '\0') {
        return -1;
    }

    size_t idx = 0;
    if (resolve_path_entry(name, 0, &idx) != 0 || idx >= active_sb.entry_count) {
        return -1;
    }

    if (out_info != 0) {
        fill_file_info(idx, out_info);
    }
    return 0;
}

int vfs_stat(const char *name, struct vfs_file_info *out_info) {
    return vfs_find_file(name, out_info);
}

int vfs_read_file(const char *name, void *buf, size_t max_len, size_t *out_read) {
    if (!mounted || name == 0 || buf == 0 || max_len == 0) {
        return -1;
    }

    size_t idx = 0;
    if (resolve_path_entry(name, VFS_TYPE_FILE, &idx) != 0 || idx >= active_sb.entry_count) {
        return -1;
    }

    struct vfs_file_info info;
    fill_file_info(idx, &info);

    size_t to_copy = info.size;
    if (to_copy > max_len) {
        to_copy = max_len;
    }

    uint8_t sector_buf[BLOCK_SECTOR_SIZE];
    uint8_t *dst = (uint8_t *)buf;
    size_t copied = 0;
    uint32_t cur_sector = info.start_sector;

    while (copied < to_copy) {
        if (block_read_sectors(mounted_block_index, cur_sector, 1U, sector_buf) != 0) {
            return -1;
        }
        size_t chunk = to_copy - copied;
        if (chunk > (size_t)BLOCK_SECTOR_SIZE) {
            chunk = (size_t)BLOCK_SECTOR_SIZE;
        }
        for (size_t i = 0; i < chunk; i++) {
            dst[copied + i] = sector_buf[i];
        }
        copied += chunk;
        cur_sector++;
    }

    if (out_read != 0) {
        *out_read = copied;
    }
    return 0;
}

int vfs_write_file(const char *name, const void *buf, size_t len) {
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
    active_sb.entries[target_idx].reserved[0] = 0;
    active_sb.entries[target_idx].reserved[1] = 0;

    if (target_idx == active_sb.entry_count) {
        active_sb.entry_count++;
    }

    return persist_superblock();
}

int vfs_append_file(const char *name, const void *buf, size_t len) {
    if (!mounted || name == 0 || *name == '\0' || (buf == 0 && len > 0)) {
        return -1;
    }

    size_t idx = 0;
    if (resolve_path_entry(name, VFS_TYPE_FILE, &idx) != 0) {
        return vfs_write_file(name, buf, len);
    }

    struct vfs_file_info existing;
    fill_file_info(idx, &existing);

    if ((size_t)existing.size + len > VFS_MAX_FILE_BYTES) {
        return -1;
    }

    uint8_t combined[VFS_MAX_FILE_BYTES];
    size_t read_bytes = 0;
    if (existing.size > 0) {
        if (vfs_read_file(name, combined, (size_t)existing.size, &read_bytes) != 0) {
            return -1;
        }
    }

    const uint8_t *add_src = (const uint8_t *)buf;
    for (size_t i = 0; i < len; i++) {
        combined[read_bytes + i] = add_src[i];
    }

    return vfs_write_file(name, combined, read_bytes + len);
}

int vfs_truncate_file(const char *name, size_t new_size) {
    if (!mounted || name == 0 || *name == '\0' || new_size > VFS_MAX_FILE_BYTES) {
        return -1;
    }

    size_t idx = 0;
    if (resolve_path_entry(name, VFS_TYPE_FILE, &idx) != 0 || idx >= active_sb.entry_count) {
        return -1;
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
            return -1;
        }
    }

    return vfs_write_file(name, buffer, new_size);
}

int vfs_delete_file(const char *name) {
    if (!mounted || name == 0 || *name == '\0') {
        return -1;
    }

    size_t found_idx = 0;
    if (resolve_path_entry(name, VFS_TYPE_FILE, &found_idx) != 0 || found_idx >= active_sb.entry_count) {
        return -1;
    }

    return remove_entry_at(found_idx);
}

static int directory_is_within(uint8_t dir_idx, size_t ancestor_idx) {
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

int vfs_rename_file(const char *old_path, const char *new_path) {
    if (!mounted || old_path == 0 || new_path == 0 || *old_path == '\0' || *new_path == '\0') {
        return -1;
    }

    size_t src_idx = 0;
    if (resolve_path_entry(old_path, 0, &src_idx) != 0 || src_idx >= active_sb.entry_count) {
        return -1;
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
        return -1;
    }

    if (entry_type_of(&active_sb.entries[src_idx]) == VFS_TYPE_DIR) {
        if (dest_parent == (uint8_t)src_idx || directory_is_within(dest_parent, src_idx)) {
            return -1;
        }
    }

    size_t existing_idx = 0;
    if (find_entry_in_dir(dest_parent, dest_leaf, 0, &existing_idx) == 0) {
        if (existing_idx == src_idx) {
            return 0;
        }
        return -1;
    }

    copy_name_safe(active_sb.entries[src_idx].name, dest_leaf);
    active_sb.entries[src_idx].parent_index = dest_parent;
    rebuild_cwd_path();
    return persist_superblock();
}

int vfs_mkdir(const char *name) {
    if (!mounted || name == 0 || *name == '\0') {
        return -1;
    }

    uint8_t parent_dir = 0xFFU;
    char leaf[VFS_NAME_MAX];
    if (resolve_parent_and_leaf(name, &parent_dir, leaf) != 0) {
        return -1;
    }

    size_t existing_idx = 0;
    if (find_entry_in_dir(parent_dir, leaf, 0, &existing_idx) == 0) {
        return -1;
    }
    if (active_sb.entry_count >= VFS_MAX_ENTRIES) {
        return -1;
    }

    size_t target_idx = active_sb.entry_count;
    copy_name_safe(active_sb.entries[target_idx].name, leaf);
    active_sb.entries[target_idx].start_sector = 0;
    active_sb.entries[target_idx].size_bytes = 0;
    active_sb.entries[target_idx].entry_type = VFS_TYPE_DIR;
    active_sb.entries[target_idx].parent_index = parent_dir;
    active_sb.entries[target_idx].reserved[0] = 0;
    active_sb.entries[target_idx].reserved[1] = 0;
    active_sb.entry_count++;

    return persist_superblock();
}

int vfs_rmdir(const char *name) {
    if (!mounted || name == 0 || *name == '\0') {
        return -1;
    }

    size_t idx = 0;
    if (resolve_path_entry(name, VFS_TYPE_DIR, &idx) != 0 || idx >= active_sb.entry_count) {
        return -1;
    }

    if (entry_type_of(&active_sb.entries[idx]) != VFS_TYPE_DIR) {
        return -1;
    }
    if (current_dir_index == (uint8_t)idx) {
        return -1;
    }

    for (size_t i = 0; i < active_sb.entry_count; i++) {
        if (active_sb.entries[i].parent_index == (uint8_t)idx) {
            return -1;
        }
    }

    return remove_entry_at(idx);
}

int vfs_chdir(const char *path) {
    if (!mounted || path == 0 || *path == '\0') {
        return -1;
    }

    size_t idx = 0;
    if (resolve_path_entry(path, VFS_TYPE_DIR, &idx) != 0) {
        return -1;
    }
    if (idx != 0xFFU) {
        if (idx >= active_sb.entry_count) {
            return -1;
        }
        if (entry_type_of(&active_sb.entries[idx]) != VFS_TYPE_DIR) {
            return -1;
        }
    }

    current_dir_index = (uint8_t)idx;
    rebuild_cwd_path();
    return 0;
}

const char *vfs_getcwd(void) {
    return current_dir_path;
}
