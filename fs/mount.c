#include "vfs_internal.h"

int vfs_mount_block(size_t block_index) {
    spinlock_init(&vfs_lock);
    spinlock_acquire(&vfs_lock);
    mounted = 0;
    current_dir_index = 0xFFU;
    rebuild_cwd_path();

    if (block_index >= block_get_count()) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t sb_sectors = (sizeof(struct vfs_superblock) + BLOCK_SECTOR_SIZE - 1U) / BLOCK_SECTOR_SIZE;
    uint8_t raw_buf[BLOCK_SECTOR_SIZE * 8U];
    if (sb_sectors == 0 || sb_sectors > 8U) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    if (block_read_sectors(block_index, VFS_SUPERBLOCK_LBA, (uint32_t)sb_sectors, raw_buf) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    const uint8_t *src = raw_buf;
    uint8_t *dst = (uint8_t *)&active_sb;
    for (size_t i = 0; i < sizeof(struct vfs_superblock); i++) {
        dst[i] = src[i];
    }

    if (active_sb.magic != VFS_MAGIC || active_sb.entry_count > VFS_MAX_ENTRIES) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    mounted_block_index = block_index;
    mounted = 1;
    do { __typeof__(0) lock_rc = (0); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}

int vfs_is_mounted(void) {
    spinlock_acquire(&vfs_lock);
    do { __typeof__(mounted) lock_rc = (mounted); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}

size_t vfs_entry_count(void) {
    spinlock_acquire(&vfs_lock);
    if (!mounted) {
        do { __typeof__(0) lock_rc = (0); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    size_t count = 0;
    for (size_t i = 0; i < active_sb.entry_count; i++) {
        if (active_sb.entries[i].parent_index == current_dir_index) {
            count++;
        }
    }
    do { __typeof__(count) lock_rc = (count); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}
