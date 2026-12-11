#ifndef FS_VFS_H
#define FS_VFS_H

#include <stddef.h>
#include <stdint.h>

#define VFS_NAME_MAX    32U
#define VFS_MAX_ENTRIES 16U
#define VFS_MAGIC       0x52465331U

struct vfs_file_info {
    char name[VFS_NAME_MAX];
    uint32_t size;
    uint32_t start_sector;
};

int vfs_mount_block(size_t block_index);
int vfs_is_mounted(void);
size_t vfs_entry_count(void);
int vfs_get_entry(size_t index, struct vfs_file_info *out_info);
int vfs_find_file(const char *name, struct vfs_file_info *out_info);
int vfs_stat(const char *name, struct vfs_file_info *out_info);
int vfs_read_file(const char *name, void *buf, size_t max_len, size_t *out_read);
int vfs_write_file(const char *name, const void *buf, size_t len);
int vfs_append_file(const char *name, const void *buf, size_t len);
int vfs_truncate_file(const char *name, size_t new_size);
int vfs_delete_file(const char *name);

#endif
