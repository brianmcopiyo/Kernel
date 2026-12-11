#include "vfs.h"
#include "../block/block.h"

#define VFS_SUPERBLOCK_LBA 1ULL
#define VFS_DATA_START_LBA 8U
#define VFS_MAX_FILE_BYTES 4096U

struct __attribute__((packed)) vfs_disk_entry {
    char name[VFS_NAME_MAX];
    uint32_t start_sector;
    uint32_t size_bytes;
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
}

static int persist_superblock(void) {
    size_t sb_sectors = (sizeof(struct vfs_superblock) + BLOCK_SECTOR_SIZE - 1U) / BLOCK_SECTOR_SIZE;
    uint8_t raw_buf[BLOCK_SECTOR_SIZE * 4U];
    if (sb_sectors == 0 || sb_sectors > 4U) {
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
        if (i == existing_idx) {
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

int vfs_mount_block(size_t block_index) {
    mounted = 0;

    if (block_index >= block_get_count()) {
        return -1;
    }

    size_t sb_sectors = (sizeof(struct vfs_superblock) + BLOCK_SECTOR_SIZE - 1U) / BLOCK_SECTOR_SIZE;
    uint8_t raw_buf[BLOCK_SECTOR_SIZE * 4U];
    if (sb_sectors == 0 || sb_sectors > 4U) {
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
    return (size_t)active_sb.entry_count;
}

int vfs_get_entry(size_t index, struct vfs_file_info *out_info) {
    if (!mounted || out_info == 0 || index >= active_sb.entry_count) {
        return -1;
    }

    copy_name_safe(out_info->name, active_sb.entries[index].name);
    out_info->size = active_sb.entries[index].size_bytes;
    out_info->start_sector = active_sb.entries[index].start_sector;
    return 0;
}

int vfs_find_file(const char *name, struct vfs_file_info *out_info) {
    if (!mounted || name == 0 || *name == '\0') {
        return -1;
    }

    for (size_t i = 0; i < active_sb.entry_count; i++) {
        char entry_name[VFS_NAME_MAX];
        copy_name_safe(entry_name, active_sb.entries[i].name);
        if (str_eq(entry_name, name)) {
            if (out_info != 0) {
                copy_name_safe(out_info->name, entry_name);
                out_info->size = active_sb.entries[i].size_bytes;
                out_info->start_sector = active_sb.entries[i].start_sector;
            }
            return 0;
        }
    }

    return -1;
}

int vfs_stat(const char *name, struct vfs_file_info *out_info) {
    return vfs_find_file(name, out_info);
}

int vfs_read_file(const char *name, void *buf, size_t max_len, size_t *out_read) {
    if (!mounted || name == 0 || buf == 0 || max_len == 0) {
        return -1;
    }

    struct vfs_file_info info;
    if (vfs_find_file(name, &info) != 0) {
        return -1;
    }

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

    size_t target_idx = VFS_MAX_ENTRIES;
    for (size_t i = 0; i < active_sb.entry_count; i++) {
        char entry_name[VFS_NAME_MAX];
        copy_name_safe(entry_name, active_sb.entries[i].name);
        if (str_eq(entry_name, name)) {
            target_idx = i;
            break;
        }
    }

    if (target_idx == VFS_MAX_ENTRIES) {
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

    copy_name_safe(active_sb.entries[target_idx].name, name);
    active_sb.entries[target_idx].start_sector = start_sector;
    active_sb.entries[target_idx].size_bytes = (uint32_t)len;

    if (target_idx == active_sb.entry_count) {
        active_sb.entry_count++;
    }

    return persist_superblock();
}

int vfs_append_file(const char *name, const void *buf, size_t len) {
    if (!mounted || name == 0 || *name == '\0' || (buf == 0 && len > 0)) {
        return -1;
    }

    struct vfs_file_info existing;
    if (vfs_find_file(name, &existing) != 0) {
        return vfs_write_file(name, buf, len);
    }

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

    struct vfs_file_info existing;
    if (vfs_find_file(name, &existing) != 0) {
        return -1;
    }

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

    size_t found_idx = VFS_MAX_ENTRIES;
    for (size_t i = 0; i < active_sb.entry_count; i++) {
        char entry_name[VFS_NAME_MAX];
        copy_name_safe(entry_name, active_sb.entries[i].name);
        if (str_eq(entry_name, name)) {
            found_idx = i;
            break;
        }
    }

    if (found_idx == VFS_MAX_ENTRIES) {
        return -1;
    }

    for (size_t i = found_idx; i + 1U < active_sb.entry_count; i++) {
        copy_disk_entry(&active_sb.entries[i], &active_sb.entries[i + 1U]);
    }

    active_sb.entry_count--;
    for (size_t i = 0; i < VFS_NAME_MAX; i++) {
        active_sb.entries[active_sb.entry_count].name[i] = '\0';
    }
    active_sb.entries[active_sb.entry_count].start_sector = 0;
    active_sb.entries[active_sb.entry_count].size_bytes = 0;

    return persist_superblock();
}
