#include "vfs.h"
#include "../block/block.h"
#include "../core/auth.h"
#include "../core/smp.h"

static spinlock_t vfs_lock;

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

static int mounted = 0;
static size_t mounted_block_index = 0;
static struct vfs_superblock active_sb;
static uint8_t current_dir_index = 0xFFU;
static char current_dir_path[VFS_PATH_MAX] = "/";
static uint8_t transfer_buffer[VFS_MAX_FILE_BYTES];
static uint8_t compress_buffer[VFS_MAX_FILE_BYTES * 2U];
static uint8_t decompress_buffer[VFS_MAX_FILE_BYTES];
static int access_restricted = 0;
static int app_signed = 0;
static int unsigned_restrict = 1;
static int signed_protect = 0;
static char app_allow[96];

static const char *const protected_paths[] = {
    "/sys",
    "/boot",
    "/etc",
    "/kernel",
    "/aliases.cfg",
    "/packages.db",
    "/store",
    "/store/registry.db",
    "/apps/registry.db",
    "/etc/users.db",
    "/etc/perms.db",
    "/boot/kernel.elf",
    "/store/staging/kernel.elf",
    "/store/system.next",
    "/store/staging"
};

static char path_lower(char c) {
    if (c >= 'A' && c <= 'Z') {
        return (char)(c + 32);
    }
    return c;
}

int vfs_normalize_path(const char *path, char *out, size_t cap) {
    if (path == 0 || out == 0 || cap < 2U) {
        return -1;
    }

    for (size_t c = 0; path[c] != '\0'; c++) {
        unsigned char ch = (unsigned char)path[c];
        if (ch < 32U) {
            return -1;
        }
    }

    char joined[VFS_PATH_MAX * 2U];
    size_t pos = 0;
    if (path[0] != '/' && path[0] != '\\') {
        const char *cwd = current_dir_path;
        for (size_t i = 0; cwd[i] != '\0' && pos + 1U < sizeof(joined); i++) {
            joined[pos++] = (cwd[i] == '\\') ? '/' : cwd[i];
        }
        if (pos == 0 || joined[pos - 1U] != '/') {
            if (pos + 1U < sizeof(joined)) {
                joined[pos++] = '/';
            }
        }
    }
    for (size_t i = 0; path[i] != '\0' && pos + 1U < sizeof(joined); i++) {
        joined[pos++] = (path[i] == '\\') ? '/' : path[i];
    }
    joined[pos] = '\0';

    char parts[16][VFS_NAME_MAX];
    size_t depth = 0;
    size_t i = 0;
    while (joined[i] != '\0') {
        while (joined[i] == '/') {
            i++;
        }
        if (joined[i] == '\0') {
            break;
        }
        char component[VFS_NAME_MAX];
        size_t n = 0;
        while (joined[i] != '\0' && joined[i] != '/') {
            if (n + 1U < VFS_NAME_MAX) {
                component[n++] = path_lower(joined[i]);
            }
            i++;
        }
        component[n] = '\0';
        if (component[0] == '.' && component[1] == '\0') {
            continue;
        }
        if (component[0] == '.' && component[1] == '.' && component[2] == '\0') {
            if (depth > 0) {
                depth--;
            }
            continue;
        }
        if (depth < 16U) {
            size_t k = 0;
            while (k + 1U < VFS_NAME_MAX && component[k] != '\0') {
                parts[depth][k] = component[k];
                k++;
            }
            parts[depth][k] = '\0';
            depth++;
        }
    }

    size_t out_pos = 0;
    out[out_pos++] = '/';
    for (size_t p = 0; p < depth; p++) {
        if (p > 0 && out_pos + 1U < cap) {
            out[out_pos++] = '/';
        }
        for (size_t k = 0; parts[p][k] != '\0' && out_pos + 1U < cap; k++) {
            out[out_pos++] = parts[p][k];
        }
    }
    out[out_pos] = '\0';
    return 0;
}

static int path_equals_or_under(const char *path, const char *prefix) {
    size_t n = 0;
    while (prefix[n] != '\0') {
        if (path[n] != prefix[n]) {
            return 0;
        }
        n++;
    }
    return path[n] == '\0' || path[n] == '/';
}

int vfs_path_protected(const char *path) {
    char normalized[VFS_PATH_MAX];
    if (vfs_normalize_path(path, normalized, sizeof(normalized)) != 0) {
        return 1;
    }
    size_t count = sizeof(protected_paths) / sizeof(protected_paths[0]);
    for (size_t i = 0; i < count; i++) {
        if (path_equals_or_under(normalized, protected_paths[i])) {
            return 1;
        }
    }
    return 0;
}

size_t vfs_protected_count(void) {
    return sizeof(protected_paths) / sizeof(protected_paths[0]);
}

const char *vfs_protected_name(size_t index) {
    if (index >= vfs_protected_count()) {
        return "";
    }
    return protected_paths[index];
}

void vfs_set_restricted(int restricted) {
    access_restricted = restricted ? 1 : 0;
}

int vfs_restricted(void) {
    return access_restricted;
}

void vfs_set_app_policy(int signed_package, const char *allow_list) {
    app_signed = signed_package ? 1 : 0;
    size_t i = 0;
    if (allow_list != 0) {
        while (allow_list[i] != '\0' && i + 1U < sizeof(app_allow)) {
            app_allow[i] = allow_list[i];
            i++;
        }
    }
    app_allow[i] = '\0';
}

void vfs_set_unsigned_restrict(int enforced) {
    unsigned_restrict = enforced ? 1 : 0;
}

int vfs_unsigned_restrict(void) {
    return unsigned_restrict;
}

void vfs_set_signed_protect(int allowed) {
    signed_protect = allowed ? 1 : 0;
}

int vfs_signed_protect(void) {
    return signed_protect;
}

static int allow_covers(const char *normalized) {
    size_t i = 0;
    while (app_allow[i] != '\0') {
        while (app_allow[i] == ' ' || app_allow[i] == ',') {
            i++;
        }
        if (app_allow[i] == '\0') {
            break;
        }
        char item[VFS_PATH_MAX];
        size_t n = 0;
        while (app_allow[i] != '\0' && app_allow[i] != ',') {
            if (n + 1U < sizeof(item)) {
                item[n++] = app_allow[i];
            }
            i++;
        }
        while (n > 0 && item[n - 1U] == ' ') {
            n--;
        }
        item[n] = '\0';
        char allowed[VFS_PATH_MAX];
        if (item[0] != '\0' && vfs_normalize_path(item, allowed, sizeof(allowed)) == 0) {
            if (path_equals_or_under(normalized, allowed)) {
                return 1;
            }
        }
    }
    return 0;
}

int vfs_path_allowed(const char *path, int op) {
    if (!vfs_path_protected(path)) {
        return 1;
    }
    char normalized[VFS_PATH_MAX];
    if (vfs_normalize_path(path, normalized, sizeof(normalized)) != 0) {
        return 0;
    }
    if (app_signed) {
        return signed_protect && allow_covers(normalized);
    }
    if (op == VFS_OP_READ && !unsigned_restrict) {
        return 1;
    }
    return 0;
}

static int resolve_path_entry(const char *path, uint8_t required_type, size_t *out_idx);

static int guard_path(const char *path, int op) {
    if (!access_restricted) {
        return 0;
    }
    if (path == 0 || path[0] == '\0') {
        return -1;
    }
    return vfs_path_allowed(path, op) ? 0 : -1;
}

static void build_entry_path(size_t idx, char *out, size_t cap) {
    const char *segments[VFS_MAX_ENTRIES];
    size_t depth = 0;
    size_t cur = idx;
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
    if (cap == 0) {
        return;
    }
    out[pos++] = '/';
    for (size_t i = depth; i > 0; i--) {
        const char *seg = segments[i - 1U];
        for (size_t j = 0; seg[j] != '\0' && pos + 1U < cap; j++) {
            out[pos++] = seg[j];
        }
        if (i > 1U && pos + 1U < cap) {
            out[pos++] = '/';
        }
    }
    if (pos < cap) {
        out[pos] = '\0';
    } else {
        out[cap - 1U] = '\0';
    }
}

static int guard_tree_write(const char *path) {
    if (!access_restricted) {
        return 0;
    }
    if (guard_path(path, VFS_OP_WRITE) != 0) {
        return -1;
    }
    if (!mounted) {
        return 0;
    }
    size_t idx = 0;
    if (resolve_path_entry(path, VFS_TYPE_DIR, &idx) != 0 || idx >= active_sb.entry_count) {
        return 0;
    }
    for (size_t i = 0; i < active_sb.entry_count; i++) {
        size_t cur = i;
        size_t guard = 0;
        int inside = (i == idx) ? 1 : 0;
        while (!inside && cur < active_sb.entry_count && guard < VFS_MAX_ENTRIES) {
            if (active_sb.entries[cur].parent_index == 0xFFU) {
                break;
            }
            cur = active_sb.entries[cur].parent_index;
            if (cur == idx) {
                inside = 1;
            }
            guard++;
        }
        if (inside) {
            char child[VFS_PATH_MAX];
            build_entry_path(i, child, sizeof(child));
            if (vfs_path_protected(child) && !vfs_path_allowed(child, VFS_OP_WRITE)) {
                return -1;
            }
        }
    }
    return 0;
}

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
    dst->entry_flags = src->entry_flags;
    dst->reserved = src->reserved;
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
    out_info->flags = active_sb.entries[idx].entry_flags;
}

static int read_entry_bytes(size_t idx, uint8_t *buf, size_t max_len, size_t *out_read) {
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

static int write_file_bytes(const char *name, const void *buf, size_t len, uint8_t flags) {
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
    active_sb.entries[target_idx].entry_flags = flags;
    active_sb.entries[target_idx].reserved = 0;

    if (target_idx == active_sb.entry_count) {
        active_sb.entry_count++;
    }

    return persist_superblock();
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
    active_sb.entries[active_sb.entry_count].entry_flags = 0;
    active_sb.entries[active_sb.entry_count].reserved = 0;

    rebuild_cwd_path();
    return persist_superblock();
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

static int entry_is_descendant(size_t idx, size_t ancestor_idx) {
    if (idx >= active_sb.entry_count) {
        return 0;
    }
    uint8_t cur = active_sb.entries[idx].parent_index;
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

static int directory_has_children(size_t idx) {
    for (size_t i = 0; i < active_sb.entry_count; i++) {
        if (active_sb.entries[i].parent_index == (uint8_t)idx) {
            return 1;
        }
    }
    return 0;
}

static int current_dir_is_inside(size_t dir_idx) {
    if (current_dir_index == 0xFFU) {
        return 0;
    }
    if ((size_t)current_dir_index == dir_idx) {
        return 1;
    }
    return entry_is_descendant((size_t)current_dir_index, dir_idx);
}

static void refresh_subtree_parents(size_t dir_idx) {
    for (size_t i = 0; i < active_sb.entry_count; i++) {
        if (active_sb.entries[i].parent_index == (uint8_t)dir_idx) {
            active_sb.entries[i].parent_index = (uint8_t)dir_idx;
        }
    }
}

static int resolve_destination_path(const char *src_path, const char *dst_path, char *out_path, size_t out_size) {
    if (src_path == 0 || dst_path == 0 || out_path == 0 || out_size == 0) {
        return -1;
    }

    size_t dst_idx = 0;
    if (resolve_path_entry(dst_path, VFS_TYPE_DIR, &dst_idx) == 0 &&
        (dst_idx == 0xFFU ||
         (dst_idx < active_sb.entry_count &&
          entry_type_of(&active_sb.entries[dst_idx]) == VFS_TYPE_DIR))) {
        uint8_t parent_dir = 0xFFU;
        char leaf[VFS_NAME_MAX];
        if (resolve_parent_and_leaf(src_path, &parent_dir, leaf) != 0) {
            return -1;
        }

        size_t pos = 0;
        for (size_t i = 0; dst_path[i] != '\0' && pos + 1U < out_size; i++) {
            out_path[pos++] = dst_path[i];
        }
        if (pos > 0 && out_path[pos - 1U] != '/' && pos + 1U < out_size) {
            out_path[pos++] = '/';
        }
        for (size_t i = 0; leaf[i] != '\0' && pos + 1U < out_size; i++) {
            out_path[pos++] = leaf[i];
        }
        out_path[pos] = '\0';
        return 0;
    }

    size_t n = 0;
    while (dst_path[n] != '\0' && n + 1U < out_size) {
        out_path[n] = dst_path[n];
        n++;
    }
    out_path[n] = '\0';
    return 0;
}

static int rle_compress(const uint8_t *src, size_t len, uint8_t *dst, size_t dst_max, size_t *out_len) {
    size_t in = 0;
    size_t out = 0;

    while (in < len) {
        uint8_t value = src[in];
        size_t run = 1;
        while (in + run < len && src[in + run] == value && run < VFS_RLE_MAX_RUN) {
            run++;
        }

        if (run >= 3U || value == VFS_RLE_MARKER) {
            if (out + 3U > dst_max) {
                return -1;
            }
            dst[out++] = (uint8_t)VFS_RLE_MARKER;
            dst[out++] = (uint8_t)run;
            dst[out++] = value;
            in += run;
        } else {
            for (size_t i = 0; i < run; i++) {
                if (out + 1U > dst_max) {
                    return -1;
                }
                dst[out++] = value;
            }
            in += run;
        }
    }

    if (out_len != 0) {
        *out_len = out;
    }
    return 0;
}

static int rle_decompress(const uint8_t *src, size_t len, uint8_t *dst, size_t dst_max, size_t *out_len) {
    size_t in = 0;
    size_t out = 0;

    while (in < len) {
        uint8_t value = src[in++];
        if (value != (uint8_t)VFS_RLE_MARKER) {
            if (out + 1U > dst_max) {
                return -1;
            }
            dst[out++] = value;
            continue;
        }

        if (in >= len) {
            return -1;
        }
        uint8_t count = src[in++];
        if (count == 0) {
            if (out + 1U > dst_max) {
                return -1;
            }
            dst[out++] = (uint8_t)VFS_RLE_MARKER;
            continue;
        }
        if (in >= len) {
            return -1;
        }
        uint8_t repeated = src[in++];
        if (out + (size_t)count > dst_max) {
            return -1;
        }
        for (uint8_t i = 0; i < count; i++) {
            dst[out++] = repeated;
        }
    }

    if (out_len != 0) {
        *out_len = out;
    }
    return 0;
}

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

int vfs_get_entry(size_t index, struct vfs_file_info *out_info) {
    spinlock_acquire(&vfs_lock);
    if (!mounted || out_info == 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t seen = 0;
    for (size_t i = 0; i < active_sb.entry_count; i++) {
        if (active_sb.entries[i].parent_index == current_dir_index) {
            if (seen == index) {
                fill_file_info(i, out_info);
                do { __typeof__(0) lock_rc = (0); spinlock_release(&vfs_lock); return lock_rc; } while (0);
            }
            seen++;
        }
    }
    do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}

int vfs_find_file(const char *name, struct vfs_file_info *out_info) {
    spinlock_acquire(&vfs_lock);
    if (!mounted || name == 0 || *name == '\0') {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t idx = 0;
    if (resolve_path_entry(name, 0, &idx) != 0 || idx >= active_sb.entry_count) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    if (out_info != 0) {
        fill_file_info(idx, out_info);
    }
    do { __typeof__(0) lock_rc = (0); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}

int vfs_stat(const char *name, struct vfs_file_info *out_info) {
    spinlock_acquire(&vfs_lock);
    if (guard_path(name, VFS_OP_READ) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (auth_guard_path(name, 0) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    do { __typeof__(vfs_find_file(name, out_info)) lock_rc = (vfs_find_file(name, out_info)); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}

int vfs_read_file(const char *name, void *buf, size_t max_len, size_t *out_read) {
    spinlock_acquire(&vfs_lock);
    if (!mounted || name == 0 || buf == 0 || max_len == 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (guard_path(name, VFS_OP_READ) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (auth_guard_path(name, 0) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t idx = 0;
    if (resolve_path_entry(name, VFS_TYPE_FILE, &idx) != 0 || idx >= active_sb.entry_count) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    do { __typeof__(read_entry_bytes(idx, (uint8_t *)buf, max_len, out_read)) lock_rc = (read_entry_bytes(idx, (uint8_t *)buf, max_len, out_read)); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}

int vfs_write_file(const char *name, const void *buf, size_t len) {
    spinlock_acquire(&vfs_lock);
    if (guard_path(name, VFS_OP_WRITE) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (auth_guard_path(name, 1) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    int existed = vfs_find_file(name, 0) == 0;
    int rc = write_file_bytes(name, buf, len, 0);
    if (rc == 0 && !existed) {
        auth_note_created(name);
    }
    do { __typeof__(rc) lock_rc = (rc); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}

int vfs_append_file(const char *name, const void *buf, size_t len) {
    spinlock_acquire(&vfs_lock);
    if (!mounted || name == 0 || *name == '\0' || (buf == 0 && len > 0)) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (guard_path(name, VFS_OP_WRITE) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (auth_guard_path(name, 1) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t idx = 0;
    if (resolve_path_entry(name, VFS_TYPE_FILE, &idx) != 0) {
        do { __typeof__(vfs_write_file(name, buf, len)) lock_rc = (vfs_write_file(name, buf, len)); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    struct vfs_file_info existing;
    fill_file_info(idx, &existing);

    if ((size_t)existing.size + len > VFS_MAX_FILE_BYTES) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    uint8_t combined[VFS_MAX_FILE_BYTES];
    size_t read_bytes = 0;
    if (existing.size > 0) {
        if (vfs_read_file(name, combined, (size_t)existing.size, &read_bytes) != 0) {
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
        }
    }

    const uint8_t *add_src = (const uint8_t *)buf;
    for (size_t i = 0; i < len; i++) {
        combined[read_bytes + i] = add_src[i];
    }

    do { __typeof__(vfs_write_file(name, combined, read_bytes + len)) lock_rc = (vfs_write_file(name, combined, read_bytes + len)); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}

int vfs_truncate_file(const char *name, size_t new_size) {
    spinlock_acquire(&vfs_lock);
    if (!mounted || name == 0 || *name == '\0' || new_size > VFS_MAX_FILE_BYTES) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (guard_path(name, VFS_OP_WRITE) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (auth_guard_path(name, 1) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t idx = 0;
    if (resolve_path_entry(name, VFS_TYPE_FILE, &idx) != 0 || idx >= active_sb.entry_count) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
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
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
        }
    }

    do { __typeof__(vfs_write_file(name, buffer, new_size)) lock_rc = (vfs_write_file(name, buffer, new_size)); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}

int vfs_delete_file(const char *name) {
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

    size_t found_idx = 0;
    if (resolve_path_entry(name, VFS_TYPE_FILE, &found_idx) != 0 || found_idx >= active_sb.entry_count) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    int rc = remove_entry_at(found_idx);
    if (rc == 0) {
        auth_note_removed(name);
    }
    do { __typeof__(rc) lock_rc = (rc); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}

int vfs_copy_file(const char *src_path, const char *dst_path) {
    spinlock_acquire(&vfs_lock);
    if (!mounted || src_path == 0 || dst_path == 0 || *src_path == '\0' || *dst_path == '\0') {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (guard_path(src_path, VFS_OP_READ) != 0 || guard_path(dst_path, VFS_OP_WRITE) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (auth_guard_path(src_path, 0) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t src_idx = 0;
    if (resolve_path_entry(src_path, VFS_TYPE_FILE, &src_idx) != 0 || src_idx >= active_sb.entry_count) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    char target_path[VFS_PATH_MAX];
    if (resolve_destination_path(src_path, dst_path, target_path, VFS_PATH_MAX) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (guard_path(target_path, VFS_OP_WRITE) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (auth_guard_path(target_path, 1) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t dst_idx = 0;
    if (resolve_path_entry(target_path, VFS_TYPE_FILE, &dst_idx) == 0 && dst_idx == src_idx) {
        do { __typeof__(0) lock_rc = (0); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    int dst_existed = vfs_find_file(target_path, 0) == 0;

    size_t read_bytes = 0;
    uint8_t flags = active_sb.entries[src_idx].entry_flags;
    if (active_sb.entries[src_idx].size_bytes > 0) {
        if (read_entry_bytes(src_idx, transfer_buffer, VFS_MAX_FILE_BYTES, &read_bytes) != 0) {
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
        }
    }

    int rc = write_file_bytes(target_path, transfer_buffer, read_bytes, flags);
    if (rc == 0 && !dst_existed) {
        auth_note_created(target_path);
    }
    do { __typeof__(rc) lock_rc = (rc); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}

int vfs_rename_file(const char *old_path, const char *new_path) {
    spinlock_acquire(&vfs_lock);
    if (!mounted || old_path == 0 || new_path == 0 || *old_path == '\0' || *new_path == '\0') {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (guard_tree_write(old_path) != 0 || guard_path(new_path, VFS_OP_WRITE) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (auth_guard_path(old_path, 1) != 0 || auth_guard_path(new_path, 1) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t src_idx = 0;
    if (resolve_path_entry(old_path, 0, &src_idx) != 0 || src_idx >= active_sb.entry_count) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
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
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    if (entry_type_of(&active_sb.entries[src_idx]) == VFS_TYPE_DIR) {
        if (dest_parent == (uint8_t)src_idx || directory_is_within(dest_parent, src_idx)) {
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
        }
    }

    size_t existing_idx = 0;
    if (find_entry_in_dir(dest_parent, dest_leaf, 0, &existing_idx) == 0) {
        if (existing_idx == src_idx) {
            do { __typeof__(0) lock_rc = (0); spinlock_release(&vfs_lock); return lock_rc; } while (0);
        }
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    copy_name_safe(active_sb.entries[src_idx].name, dest_leaf);
    active_sb.entries[src_idx].parent_index = dest_parent;
    if (entry_type_of(&active_sb.entries[src_idx]) == VFS_TYPE_DIR) {
        refresh_subtree_parents(src_idx);
    }
    rebuild_cwd_path();
    do { __typeof__(persist_superblock()) lock_rc = (persist_superblock()); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}

int vfs_compress_file(const char *src_path, const char *dst_path, size_t *out_compressed_size) {
    spinlock_acquire(&vfs_lock);
    if (!mounted || src_path == 0 || dst_path == 0 || *src_path == '\0' || *dst_path == '\0') {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (auth_guard_path(src_path, 0) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t src_idx = 0;
    if (resolve_path_entry(src_path, VFS_TYPE_FILE, &src_idx) != 0 || src_idx >= active_sb.entry_count) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if ((active_sb.entries[src_idx].entry_flags & VFS_FLAG_COMPRESSED) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t read_bytes = 0;
    if (active_sb.entries[src_idx].size_bytes > 0) {
        if (read_entry_bytes(src_idx, transfer_buffer, VFS_MAX_FILE_BYTES, &read_bytes) != 0) {
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
        }
    }

    size_t compressed_len = 0;
    if (rle_compress(transfer_buffer, read_bytes, compress_buffer, sizeof(compress_buffer), &compressed_len) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (compressed_len > VFS_MAX_FILE_BYTES) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    char target_path[VFS_PATH_MAX];
    if (resolve_destination_path(src_path, dst_path, target_path, VFS_PATH_MAX) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (auth_guard_path(target_path, 1) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    int dst_existed = vfs_find_file(target_path, 0) == 0;

    if (write_file_bytes(target_path, compress_buffer, compressed_len, VFS_FLAG_COMPRESSED) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (!dst_existed) {
        auth_note_created(target_path);
    }

    if (out_compressed_size != 0) {
        *out_compressed_size = compressed_len;
    }
    do { __typeof__(0) lock_rc = (0); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}

int vfs_decompress_file(const char *src_path, const char *dst_path, size_t *out_decompressed_size) {
    spinlock_acquire(&vfs_lock);
    if (!mounted || src_path == 0 || dst_path == 0 || *src_path == '\0' || *dst_path == '\0') {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (auth_guard_path(src_path, 0) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t src_idx = 0;
    if (resolve_path_entry(src_path, VFS_TYPE_FILE, &src_idx) != 0 || src_idx >= active_sb.entry_count) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if ((active_sb.entries[src_idx].entry_flags & VFS_FLAG_COMPRESSED) == 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    size_t read_bytes = 0;
    if (active_sb.entries[src_idx].size_bytes > 0) {
        if (read_entry_bytes(src_idx, transfer_buffer, VFS_MAX_FILE_BYTES, &read_bytes) != 0) {
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
        }
    }

    size_t decompressed_len = 0;
    if (rle_decompress(transfer_buffer, read_bytes, decompress_buffer, VFS_MAX_FILE_BYTES, &decompressed_len) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }

    char target_path[VFS_PATH_MAX];
    if (resolve_destination_path(src_path, dst_path, target_path, VFS_PATH_MAX) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (auth_guard_path(target_path, 1) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    int dst_existed = vfs_find_file(target_path, 0) == 0;

    if (write_file_bytes(target_path, decompress_buffer, decompressed_len, 0) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&vfs_lock); return lock_rc; } while (0);
    }
    if (!dst_existed) {
        auth_note_created(target_path);
    }

    if (out_decompressed_size != 0) {
        *out_decompressed_size = decompressed_len;
    }
    do { __typeof__(0) lock_rc = (0); spinlock_release(&vfs_lock); return lock_rc; } while (0);
}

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
