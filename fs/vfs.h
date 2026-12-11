#ifndef FS_VFS_H
#define FS_VFS_H

#include <stddef.h>
#include <stdint.h>

#define VFS_NAME_MAX    32U
#define VFS_MAX_ENTRIES 32U
#define VFS_PATH_MAX    128U
#define VFS_MAGIC       0x52465331U

#define VFS_TYPE_FILE 1U
#define VFS_TYPE_DIR  2U

#define VFS_FLAG_COMPRESSED 0x01U

struct vfs_file_info {
    char name[VFS_NAME_MAX];
    uint32_t size;
    uint32_t start_sector;
    uint8_t type;
    uint8_t flags;
};

struct vfs_usage_info {
    uint32_t used_entries;
    uint32_t max_entries;
    uint32_t allocated_sectors;
    uint32_t total_file_bytes;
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
int vfs_copy_file(const char *src_path, const char *dst_path);
int vfs_rename_file(const char *old_path, const char *new_path);
int vfs_compress_file(const char *src_path, const char *dst_path, size_t *out_compressed_size);
int vfs_decompress_file(const char *src_path, const char *dst_path, size_t *out_decompressed_size);
int vfs_mkdir(const char *name);
int vfs_rmdir(const char *name, int recursive);
int vfs_chdir(const char *path);
const char *vfs_getcwd(void);
int vfs_get_usage(struct vfs_usage_info *out_usage);

#define VFS_OP_READ  1
#define VFS_OP_WRITE 2

int vfs_normalize_path(const char *path, char *out, size_t cap);
int vfs_path_protected(const char *path);
size_t vfs_protected_count(void);
const char *vfs_protected_name(size_t index);
void vfs_set_restricted(int restricted);
int vfs_restricted(void);
void vfs_set_app_policy(int signed_package, const char *allow_list);
void vfs_set_unsigned_restrict(int enforced);
int vfs_unsigned_restrict(void);
void vfs_set_signed_protect(int allowed);
int vfs_signed_protect(void);
int vfs_path_allowed(const char *path, int op);

#endif
