#include "internal.h"

int run_stat(const char *arg) {
    char target[VFS_PATH_MAX];
    (void)next_token(arg, target, sizeof(target));
    if (target[0] == '\0') {
        shell_emit_puts("Usage: stat <name>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }

    struct vfs_file_info info;
    if (vfs_stat(target, &info) != 0) {
        shell_emit_puts("Entry not found: ");
        shell_emit_puts(target);
        shell_emit_puts("\n");
        return -1;
    }

    shell_emit_flag_puts("name=");
    shell_emit_puts(info.name);
    shell_emit_flag_puts(" type=");
    shell_emit_puts((info.type == VFS_TYPE_DIR) ? "dir" : "file");
    shell_emit_flag_puts(" size=");
    shell_emit_put_dec(info.size);
    shell_emit_flag_puts(" sector=");
    shell_emit_put_dec(info.start_sector);
    shell_emit_flag_puts(" flags=");
    shell_emit_put_dec(info.flags);
    shell_emit_puts("\n");
    return 0;
}

int run_cat(const char *arg) {
    char target[VFS_PATH_MAX];
    (void)next_token(arg, target, sizeof(target));
    if (target[0] == '\0') {
        if (pipe_input_active) {
            shell_emit_puts(pipe_input_buffer);
            if (pipe_input_length == 0 || pipe_input_buffer[pipe_input_length - 1U] != '\n') {
                shell_emit_puts("\n");
            }
            return 0;
        }
        shell_emit_puts("Usage: cat <filename>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }

    char buf[SHELL_CAT_BUF_MAX];
    size_t read_bytes = 0;
    if (vfs_read_file(target, buf, SHELL_CAT_BUF_MAX - 1U, &read_bytes) != 0) {
        shell_emit_puts("File not found: ");
        shell_emit_puts(target);
        shell_emit_puts("\n");
        return -1;
    }

    buf[read_bytes] = '\0';
    shell_emit_puts(buf);
    if (read_bytes == 0 || buf[read_bytes - 1U] != '\n') {
        shell_emit_puts("\n");
    }
    return 0;
}

int run_write(const char *arg) {
    char filename[VFS_PATH_MAX];
    const char *rest = next_token(arg, filename, sizeof(filename));
    if (filename[0] == '\0') {
        shell_emit_puts("Usage: write <filename> <text>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }

    char payload_buf[SHELL_LINE_MAX];
    unquote_text(rest, payload_buf, sizeof(payload_buf));
    const char *payload = payload_buf;
    size_t content_len = str_len(payload_buf);
    if (content_len == 0 && pipe_input_active) {
        payload = pipe_input_buffer;
        content_len = pipe_input_length;
    }
    if (vfs_write_file(filename, payload, content_len) != 0) {
        shell_emit_puts("Write failed: ");
        shell_emit_puts(filename);
        shell_emit_puts("\n");
        return -1;
    }

    shell_emit_flag_puts("Wrote ");
    shell_emit_put_dec(content_len);
    shell_emit_flag_puts("B to ");
    shell_emit_puts(filename);
    shell_emit_puts("\n");
    return 0;
}

int run_append(const char *arg) {
    char filename[VFS_PATH_MAX];
    const char *rest = next_token(arg, filename, sizeof(filename));
    if (filename[0] == '\0') {
        shell_emit_puts("Usage: append <filename> <text>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }

    char payload_buf[SHELL_LINE_MAX];
    unquote_text(rest, payload_buf, sizeof(payload_buf));
    const char *payload = payload_buf;
    size_t content_len = str_len(payload_buf);
    if (content_len == 0 && pipe_input_active) {
        payload = pipe_input_buffer;
        content_len = pipe_input_length;
    }
    if (vfs_append_file(filename, payload, content_len) != 0) {
        shell_emit_puts("Append failed: ");
        shell_emit_puts(filename);
        shell_emit_puts("\n");
        return -1;
    }

    shell_emit_flag_puts("Appended ");
    shell_emit_put_dec(content_len);
    shell_emit_flag_puts("B to ");
    shell_emit_puts(filename);
    shell_emit_puts("\n");
    return 0;
}

int run_truncate(const char *arg) {
    char filename[VFS_PATH_MAX];
    char size_str[32];
    const char *rest = next_token(arg, filename, sizeof(filename));
    (void)next_token(rest, size_str, sizeof(size_str));

    if (filename[0] == '\0' || size_str[0] == '\0') {
        shell_emit_puts("Usage: truncate <filename> <bytes>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }

    size_t new_size = 0;
    if (parse_size_dec(size_str, &new_size) != 0) {
        shell_emit_puts("Usage: truncate <filename> <bytes>\n");
        return -1;
    }

    if (vfs_truncate_file(filename, new_size) != 0) {
        shell_emit_puts("Truncate failed: ");
        shell_emit_puts(filename);
        shell_emit_puts("\n");
        return -1;
    }

    shell_emit_flag_puts("Truncated ");
    shell_emit_puts(filename);
    shell_emit_flag_puts(" to ");
    shell_emit_put_dec(new_size);
    shell_emit_flag_puts("B\n");
    return 0;
}

int run_rm(const char *arg) {
    char opt[16];
    char target[VFS_PATH_MAX];
    const char *rest = next_token(arg, opt, sizeof(opt));
    if (opt[0] == '\0') {
        shell_emit_puts("Usage: rm [-r] <name>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }

    if (str_equals(opt, "-r")) {
        (void)next_token(rest, target, sizeof(target));
        if (target[0] == '\0') {
            shell_emit_puts("Usage: rm -r <dir>\n");
            return -1;
        }
        if (vfs_rmdir(target, 1) != 0) {
            shell_emit_puts("Remove failed: ");
            shell_emit_puts(target);
            shell_emit_puts("\n");
            return -1;
        }
        shell_emit_puts("Removed recursively ");
        shell_emit_puts(target);
        shell_emit_puts("\n");
        return 0;
    }

    if (vfs_delete_file(opt) != 0) {
        shell_emit_puts("Remove failed: ");
        shell_emit_puts(opt);
        shell_emit_puts("\n");
        return -1;
    }

    shell_emit_puts("Removed ");
    shell_emit_puts(opt);
    shell_emit_puts("\n");
    return 0;
}

int run_cp(const char *arg) {
    char src_path[VFS_PATH_MAX];
    char dst_path[VFS_PATH_MAX];
    const char *rest = next_token(arg, src_path, sizeof(src_path));
    (void)next_token(rest, dst_path, sizeof(dst_path));

    if (src_path[0] == '\0' || dst_path[0] == '\0') {
        shell_emit_puts("Usage: cp <src> <dst>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }
    if (vfs_copy_file(src_path, dst_path) != 0) {
        shell_emit_puts("Copy failed: ");
        shell_emit_puts(src_path);
        shell_emit_puts(" -> ");
        shell_emit_puts(dst_path);
        shell_emit_puts("\n");
        return -1;
    }

    shell_emit_puts("Copied ");
    shell_emit_puts(src_path);
    shell_emit_puts(" -> ");
    shell_emit_puts(dst_path);
    shell_emit_puts("\n");
    return 0;
}

int run_mv(const char *arg) {
    char src_path[VFS_PATH_MAX];
    char dst_path[VFS_PATH_MAX];
    const char *rest = next_token(arg, src_path, sizeof(src_path));
    (void)next_token(rest, dst_path, sizeof(dst_path));

    if (src_path[0] == '\0' || dst_path[0] == '\0') {
        shell_emit_puts("Usage: mv <src> <dst>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }
    if (vfs_rename_file(src_path, dst_path) != 0) {
        shell_emit_puts("Move failed: ");
        shell_emit_puts(src_path);
        shell_emit_puts(" -> ");
        shell_emit_puts(dst_path);
        shell_emit_puts("\n");
        return -1;
    }

    shell_emit_puts("Moved ");
    shell_emit_puts(src_path);
    shell_emit_puts(" -> ");
    shell_emit_puts(dst_path);
    shell_emit_puts("\n");
    return 0;
}

int run_compress(const char *arg) {
    char src_path[VFS_PATH_MAX];
    char dst_path[VFS_PATH_MAX];
    const char *rest = next_token(arg, src_path, sizeof(src_path));
    (void)next_token(rest, dst_path, sizeof(dst_path));

    if (src_path[0] == '\0' || dst_path[0] == '\0') {
        shell_emit_puts("Usage: compress <src> <dst>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }

    size_t comp_size = 0;
    if (vfs_compress_file(src_path, dst_path, &comp_size) != 0) {
        shell_emit_puts("Compress failed: ");
        shell_emit_puts(src_path);
        shell_emit_puts("\n");
        return -1;
    }

    shell_emit_puts("Compressed ");
    shell_emit_puts(src_path);
    shell_emit_puts(" -> ");
    shell_emit_puts(dst_path);
    shell_emit_puts(" (");
    shell_emit_put_dec(comp_size);
    shell_emit_puts("B)\n");
    return 0;
}

int run_decompress(const char *arg) {
    char src_path[VFS_PATH_MAX];
    char dst_path[VFS_PATH_MAX];
    const char *rest = next_token(arg, src_path, sizeof(src_path));
    (void)next_token(rest, dst_path, sizeof(dst_path));

    if (src_path[0] == '\0' || dst_path[0] == '\0') {
        shell_emit_puts("Usage: decompress <src> <dst>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }

    size_t raw_size = 0;
    if (vfs_decompress_file(src_path, dst_path, &raw_size) != 0) {
        shell_emit_puts("Decompress failed: ");
        shell_emit_puts(src_path);
        shell_emit_puts("\n");
        return -1;
    }

    shell_emit_puts("Decompressed ");
    shell_emit_puts(src_path);
    shell_emit_puts(" -> ");
    shell_emit_puts(dst_path);
    shell_emit_puts(" (");
    shell_emit_put_dec(raw_size);
    shell_emit_puts("B)\n");
    return 0;
}

int run_mkdir(const char *arg) {
    char target[VFS_PATH_MAX];
    (void)next_token(arg, target, sizeof(target));
    if (target[0] == '\0') {
        shell_emit_puts("Usage: mkdir <dir>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }
    if (vfs_mkdir(target) != 0) {
        shell_emit_puts("Mkdir failed: ");
        shell_emit_puts(target);
        shell_emit_puts("\n");
        return -1;
    }
    shell_emit_puts("Created directory ");
    shell_emit_puts(target);
    shell_emit_puts("\n");
    return 0;
}

int run_rmdir(const char *arg) {
    char opt[16];
    char target[VFS_PATH_MAX];
    const char *rest = next_token(arg, opt, sizeof(opt));
    if (opt[0] == '\0') {
        shell_emit_puts("Usage: rmdir [-r] <dir>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }

    int recursive = 0;
    const char *dir_arg = opt;
    if (str_equals(opt, "-r")) {
        recursive = 1;
        (void)next_token(rest, target, sizeof(target));
        dir_arg = target;
    }

    if (dir_arg[0] == '\0') {
        shell_emit_puts("Usage: rmdir [-r] <dir>\n");
        return -1;
    }

    if (vfs_rmdir(dir_arg, recursive) != 0) {
        shell_emit_puts("Rmdir failed: ");
        shell_emit_puts(dir_arg);
        shell_emit_puts("\n");
        return -1;
    }
    shell_emit_puts("Removed directory ");
    shell_emit_puts(dir_arg);
    shell_emit_puts("\n");
    return 0;
}

int run_cd(const char *arg) {
    char target[VFS_PATH_MAX];
    (void)next_token(arg, target, sizeof(target));
    if (target[0] == '\0') {
        target[0] = '/';
        target[1] = '\0';
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }
    if (vfs_chdir(target) != 0) {
        shell_emit_puts("Directory not found: ");
        shell_emit_puts(target);
        shell_emit_puts("\n");
        return -1;
    }
    return 0;
}

int run_pwd(void) {
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }
    shell_emit_puts(vfs_getcwd());
    shell_emit_puts("\n");
    return 0;
}

int run_df(void) {
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }

    struct vfs_usage_info usage;
    if (vfs_get_usage(&usage) != 0) {
        shell_emit_puts("Usage query failed.\n");
        return -1;
    }

    shell_emit_flag_puts("entries=");
    shell_emit_put_dec(usage.used_entries);
    shell_emit_flag_puts("/");
    shell_emit_put_dec(usage.max_entries);
    shell_emit_flag_puts(" sectors=");
    shell_emit_put_dec(usage.allocated_sectors);
    shell_emit_flag_puts(" bytes=");
    shell_emit_put_dec(usage.total_file_bytes);
    shell_emit_puts("\n");
    return 0;
}
