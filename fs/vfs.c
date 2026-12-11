#include "vfs.h"
#include "../block/block.h"

#define VFS_SUPERBLOCK_LBA 1ULL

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
    dst[i] = '\0';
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
