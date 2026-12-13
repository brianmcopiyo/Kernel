#ifndef FS_VFS_INTERNAL_H
#define FS_VFS_INTERNAL_H

#include "vfs.h"
#include "../block/block.h"
#include "../core/auth.h"
#include "../core/smp.h"

#define VFS_SUPERBLOCK_LBA 1ULL
#define VFS_DATA_START_LBA 8U
#define VFS_MAX_FILE_BYTES 4096U
#define VFS_RLE_MARKER     0xE5U
#define VFS_RLE_MAX_RUN    255U

struct __attribute__((packed)) vfs_disk_entry {
    char name[VFS_NAME_MAX];
    uint32_t start_sector;
    uint32_t size_bytes;
    uint8_t entry_type;
    uint8_t parent_index;
    uint8_t entry_flags;
    uint8_t reserved;
};

struct __attribute__((packed)) vfs_superblock {
    uint32_t magic;
    uint32_t version;
    uint32_t entry_count;
    uint32_t reserved;
    struct vfs_disk_entry entries[VFS_MAX_ENTRIES];
};

extern spinlock_t vfs_lock;
extern int mounted;
extern size_t mounted_block_index;
extern struct vfs_superblock active_sb;
extern uint8_t current_dir_index;
extern char current_dir_path[VFS_PATH_MAX];
extern uint8_t transfer_buffer[VFS_MAX_FILE_BYTES];
extern uint8_t compress_buffer[VFS_MAX_FILE_BYTES * 2U];
extern uint8_t decompress_buffer[VFS_MAX_FILE_BYTES];
extern int access_restricted;
extern int app_signed;
extern int unsigned_restrict;
extern int signed_protect;
extern char app_allow[96];

char path_lower(char c);
int path_equals_or_under(const char *path, const char *prefix);
int allow_covers(const char *normalized);
int guard_path(const char *path, int op);
void build_entry_path(size_t idx, char *out, size_t cap);
int guard_tree_write(const char *path);
int str_eq(const char *a, const char *b);
size_t str_len_local(const char *s);
void copy_name_safe(char *dst, const char *src);
void copy_disk_entry(struct vfs_disk_entry *dst, const struct vfs_disk_entry *src);
uint8_t entry_type_of(const struct vfs_disk_entry *e);
void rebuild_cwd_path(void);
int find_entry_in_dir(uint8_t dir_idx, const char *name, uint8_t required_type, size_t *out_idx);
int resolve_path_entry(const char *path, uint8_t required_type, size_t *out_idx);
int resolve_parent_and_leaf(const char *path, uint8_t *out_parent_dir, char *out_leaf);
int persist_superblock(void);
uint32_t allocate_sectors_for_file(size_t existing_idx, size_t byte_len);
void fill_file_info(size_t idx, struct vfs_file_info *out_info);
int read_entry_bytes(size_t idx, uint8_t *buf, size_t max_len, size_t *out_read);
int write_file_bytes(const char *name, const void *buf, size_t len, uint8_t flags);
int remove_entry_at(size_t found_idx);
int directory_is_within(uint8_t dir_idx, size_t ancestor_idx);
int entry_is_descendant(size_t idx, size_t ancestor_idx);
int directory_has_children(size_t idx);
int current_dir_is_inside(size_t dir_idx);
void refresh_subtree_parents(size_t dir_idx);
int resolve_destination_path(const char *src_path, const char *dst_path, char *out_path, size_t out_size);
int rle_compress(const uint8_t *src, size_t len, uint8_t *dst, size_t dst_max, size_t *out_len);
int rle_decompress(const uint8_t *src, size_t len, uint8_t *dst, size_t dst_max, size_t *out_len);

#endif
