#include "vfs_internal.h"

spinlock_t vfs_lock;
int mounted = 0;
size_t mounted_block_index = 0;
struct vfs_superblock active_sb;
uint8_t current_dir_index = 0xFFU;
char current_dir_path[VFS_PATH_MAX] = "/";
uint8_t transfer_buffer[VFS_MAX_FILE_BYTES];
uint8_t compress_buffer[VFS_MAX_FILE_BYTES * 2U];
uint8_t decompress_buffer[VFS_MAX_FILE_BYTES];
int access_restricted = 0;
int app_signed = 0;
int unsigned_restrict = 1;
int signed_protect = 0;
char app_allow[96];
