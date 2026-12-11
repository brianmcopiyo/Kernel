#include "shell.h"
#include "../arch/x86_64/pit.h"
#include "../block/block.h"
#include "../drivers/console/console.h"
#include "../drivers/pci/pci.h"
#include "../drivers/storage/ahci.h"
#include "../fs/vfs.h"
#include "../mm/pmm.h"

#define SHELL_LINE_MAX 128U
#define SHELL_CAT_BUF_MAX 4096U

static char line_buffer[SHELL_LINE_MAX];
static unsigned int line_length = 0;

static int str_equals(const char *a, const char *b) {
    while (*a != '\0' && *b != '\0') {
        if (*a != *b) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static int str_starts_with(const char *str, const char *prefix) {
    while (*prefix != '\0') {
        if (*str != *prefix) {
            return 0;
        }
        str++;
        prefix++;
    }
    return 1;
}

static size_t str_len(const char *s) {
    size_t n = 0;
    while (s[n] != '\0') {
        n++;
    }
    return n;
}

static int parse_size_dec(const char *s, size_t *out_val) {
    if (s == 0 || *s == '\0' || out_val == 0) {
        return -1;
    }
    size_t val = 0;
    while (*s != '\0') {
        if (*s < '0' || *s > '9') {
            return -1;
        }
        val = (val * 10U) + (size_t)(*s - '0');
        s++;
    }
    *out_val = val;
    return 0;
}

static const char *skip_spaces(const char *arg) {
    while (*arg == ' ') {
        arg++;
    }
    return arg;
}

static void copy_path_token(const char *arg, char *dst, size_t dst_size, const char **rest) {
    size_t n = 0;
    while (*arg != '\0' && *arg != ' ') {
        if (n + 1U < dst_size) {
            dst[n++] = *arg;
        }
        arg++;
    }
    dst[n] = '\0';
    if (rest != 0) {
        *rest = arg;
    }
}

static void print_prompt(void) {
    console_puts("> ");
}

static void print_hex_byte(uint8_t byte) {
    static const char hex_chars[] = "0123456789ABCDEF";
    console_putc(hex_chars[(byte >> 4) & 0x0FU]);
    console_putc(hex_chars[byte & 0x0FU]);
}

static void print_pci_devices(void) {
    size_t count = pci_get_device_count();
    console_puts("PCI devices: ");
    console_put_dec(count);
    console_puts("\n");
    for (size_t i = 0; i < count; i++) {
        const struct pci_device *dev = pci_get_device(i);
        if (dev == 0) {
            continue;
        }
        console_put_dec(dev->bus);
        console_puts(":");
        console_put_dec(dev->slot);
        console_puts(".");
        console_put_dec(dev->func);
        console_puts(" ");
        console_put_hex16(dev->vendor_id);
        console_puts(":");
        console_put_hex16(dev->device_id);
        console_puts(" class=");
        console_put_dec(dev->class_code);
        console_puts("/");
        console_put_dec(dev->subclass_code);
        console_puts("\n");
    }
}

static void print_disks(void) {
    size_t ahci_ports = ahci_get_port_count();
    size_t block_count = block_get_count();
    console_puts("AHCI active ports: ");
    console_put_dec(ahci_ports);
    console_puts(" Block devices: ");
    console_put_dec(block_count);
    console_puts("\n");

    for (size_t i = 0; i < block_count; i++) {
        const struct block_device *dev = block_get_device(i);
        if (dev == 0) {
            continue;
        }
        console_puts("  ");
        console_puts(dev->name);
        console_puts(" sector_size=");
        console_put_dec(dev->sector_size);
        console_puts("\n");
    }
}

static void run_readtest(void) {
    if (block_get_count() == 0) {
        console_puts("No block device available.\n");
        return;
    }

    uint8_t sector[BLOCK_SECTOR_SIZE];
    for (size_t i = 0; i < BLOCK_SECTOR_SIZE; i++) {
        sector[i] = 0;
    }

    if (block_read_sectors(0, 0, 1, sector) != 0) {
        console_puts("Sector 0 read failed.\n");
        return;
    }

    const struct block_device *dev = block_get_device(0);
    console_puts(dev->name);
    console_puts(" sector 0:");
    for (size_t i = 0; i < 16U; i++) {
        console_putc(' ');
        print_hex_byte(sector[i]);
    }
    console_puts("\n");
}

static void run_ls(void) {
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return;
    }

    size_t count = vfs_entry_count();
    console_puts("Entries: ");
    console_put_dec(count);
    console_puts("\n");

    for (size_t i = 0; i < count; i++) {
        struct vfs_file_info info;
        if (vfs_get_entry(i, &info) == 0) {
            console_puts("  ");
            console_puts(info.name);
            if (info.type == VFS_TYPE_DIR) {
                console_puts("/\n");
            } else {
                console_puts(" ");
                console_put_dec(info.size);
                console_puts("B");
                if ((info.flags & VFS_FLAG_COMPRESSED) != 0) {
                    console_puts(" compressed");
                }
                console_puts("\n");
            }
        }
    }
}

static void run_stat(const char *arg) {
    arg = skip_spaces(arg);
    if (*arg == '\0') {
        console_puts("Usage: stat <filename>\n");
        return;
    }
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return;
    }

    struct vfs_file_info info;
    if (vfs_stat(arg, &info) != 0) {
        console_puts("File not found: ");
        console_puts(arg);
        console_puts("\n");
        return;
    }

    console_puts("name=");
    console_puts(info.name);
    console_puts(" size=");
    console_put_dec(info.size);
    console_puts(" sector=");
    console_put_dec(info.start_sector);
    console_puts(" type=");
    console_puts((info.type == VFS_TYPE_DIR) ? "dir" : "file");
    if ((info.flags & VFS_FLAG_COMPRESSED) != 0) {
        console_puts(" compressed");
    }
    console_puts("\n");
}

static void run_cat(const char *arg) {
    arg = skip_spaces(arg);
    if (*arg == '\0') {
        console_puts("Usage: cat <filename>\n");
        return;
    }
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return;
    }

    char buf[SHELL_CAT_BUF_MAX];
    size_t read_bytes = 0;
    if (vfs_read_file(arg, buf, SHELL_CAT_BUF_MAX - 1U, &read_bytes) != 0) {
        console_puts("File not found: ");
        console_puts(arg);
        console_puts("\n");
        return;
    }

    buf[read_bytes] = '\0';
    console_puts(buf);
    if (read_bytes == 0 || buf[read_bytes - 1U] != '\n') {
        console_puts("\n");
    }
}

static void run_write(const char *arg) {
    arg = skip_spaces(arg);
    if (*arg == '\0') {
        console_puts("Usage: write <filename> <text>\n");
        return;
    }
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return;
    }

    char filename[VFS_PATH_MAX];
    copy_path_token(arg, filename, VFS_PATH_MAX, &arg);
    arg = skip_spaces(arg);

    size_t content_len = str_len(arg);
    if (vfs_write_file(filename, arg, content_len) != 0) {
        console_puts("Write failed: ");
        console_puts(filename);
        console_puts("\n");
        return;
    }

    console_puts("Wrote ");
    console_put_dec(content_len);
    console_puts("B to ");
    console_puts(filename);
    console_puts("\n");
}

static void run_append(const char *arg) {
    arg = skip_spaces(arg);
    if (*arg == '\0') {
        console_puts("Usage: append <filename> <text>\n");
        return;
    }
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return;
    }

    char filename[VFS_PATH_MAX];
    copy_path_token(arg, filename, VFS_PATH_MAX, &arg);
    arg = skip_spaces(arg);

    size_t content_len = str_len(arg);
    if (vfs_append_file(filename, arg, content_len) != 0) {
        console_puts("Append failed: ");
        console_puts(filename);
        console_puts("\n");
        return;
    }

    console_puts("Appended ");
    console_put_dec(content_len);
    console_puts("B to ");
    console_puts(filename);
    console_puts("\n");
}

static void run_truncate(const char *arg) {
    arg = skip_spaces(arg);
    if (*arg == '\0') {
        console_puts("Usage: truncate <filename> <size>\n");
        return;
    }
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return;
    }

    char filename[VFS_PATH_MAX];
    copy_path_token(arg, filename, VFS_PATH_MAX, &arg);
    arg = skip_spaces(arg);

    size_t new_size = 0;
    if (filename[0] == '\0' || parse_size_dec(arg, &new_size) != 0) {
        console_puts("Usage: truncate <filename> <size>\n");
        return;
    }

    if (vfs_truncate_file(filename, new_size) != 0) {
        console_puts("Truncate failed: ");
        console_puts(filename);
        console_puts("\n");
        return;
    }

    console_puts("Truncated ");
    console_puts(filename);
    console_puts(" to ");
    console_put_dec(new_size);
    console_puts("B\n");
}

static void run_rm(const char *arg) {
    arg = skip_spaces(arg);
    if (*arg == '\0') {
        console_puts("Usage: rm <filename>\n");
        return;
    }
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return;
    }

    if (vfs_delete_file(arg) != 0) {
        console_puts("Remove failed: ");
        console_puts(arg);
        console_puts("\n");
        return;
    }

    console_puts("Removed ");
    console_puts(arg);
    console_puts("\n");
}

static void run_mv(const char *arg) {
    arg = skip_spaces(arg);
    if (*arg == '\0') {
        console_puts("Usage: mv <old> <new>\n");
        return;
    }
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return;
    }

    char old_path[VFS_PATH_MAX];
    char new_path[VFS_PATH_MAX];
    copy_path_token(arg, old_path, VFS_PATH_MAX, &arg);
    arg = skip_spaces(arg);
    copy_path_token(arg, new_path, VFS_PATH_MAX, &arg);

    if (old_path[0] == '\0' || new_path[0] == '\0') {
        console_puts("Usage: mv <old> <new>\n");
        return;
    }

    if (vfs_rename_file(old_path, new_path) != 0) {
        console_puts("Move failed: ");
        console_puts(old_path);
        console_puts("\n");
        return;
    }

    console_puts("Moved ");
    console_puts(old_path);
    console_puts(" to ");
    console_puts(new_path);
    console_puts("\n");
}

static void run_cp(const char *arg) {
    arg = skip_spaces(arg);
    if (*arg == '\0') {
        console_puts("Usage: cp <src> <dst>\n");
        return;
    }
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return;
    }

    char src_path[VFS_PATH_MAX];
    char dst_path[VFS_PATH_MAX];
    copy_path_token(arg, src_path, VFS_PATH_MAX, &arg);
    arg = skip_spaces(arg);
    copy_path_token(arg, dst_path, VFS_PATH_MAX, &arg);

    if (src_path[0] == '\0' || dst_path[0] == '\0') {
        console_puts("Usage: cp <src> <dst>\n");
        return;
    }

    if (vfs_copy_file(src_path, dst_path) != 0) {
        console_puts("Copy failed: ");
        console_puts(src_path);
        console_puts("\n");
        return;
    }

    console_puts("Copied ");
    console_puts(src_path);
    console_puts(" to ");
    console_puts(dst_path);
    console_puts("\n");
}

static void run_df(void) {
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return;
    }

    struct vfs_usage_info usage;
    if (vfs_get_usage(&usage) != 0) {
        console_puts("Usage query failed.\n");
        return;
    }

    console_puts("Entries: ");
    console_put_dec(usage.used_entries);
    console_puts("/");
    console_put_dec(usage.max_entries);
    console_puts("\nAllocated sectors: ");
    console_put_dec(usage.allocated_sectors);
    console_puts("\nFile bytes: ");
    console_put_dec(usage.total_file_bytes);
    console_puts("\n");
}

static void run_compress(const char *arg) {
    arg = skip_spaces(arg);
    if (*arg == '\0') {
        console_puts("Usage: compress <src> <dst>\n");
        return;
    }
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return;
    }

    char src_path[VFS_PATH_MAX];
    char dst_path[VFS_PATH_MAX];
    copy_path_token(arg, src_path, VFS_PATH_MAX, &arg);
    arg = skip_spaces(arg);
    copy_path_token(arg, dst_path, VFS_PATH_MAX, &arg);

    if (src_path[0] == '\0' || dst_path[0] == '\0') {
        console_puts("Usage: compress <src> <dst>\n");
        return;
    }

    size_t compressed_size = 0;
    if (vfs_compress_file(src_path, dst_path, &compressed_size) != 0) {
        console_puts("Compress failed: ");
        console_puts(src_path);
        console_puts("\n");
        return;
    }

    console_puts("Compressed ");
    console_puts(src_path);
    console_puts(" to ");
    console_puts(dst_path);
    console_puts(" (");
    console_put_dec(compressed_size);
    console_puts("B)\n");
}

static void run_decompress(const char *arg) {
    arg = skip_spaces(arg);
    if (*arg == '\0') {
        console_puts("Usage: decompress <src> <dst>\n");
        return;
    }
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return;
    }

    char src_path[VFS_PATH_MAX];
    char dst_path[VFS_PATH_MAX];
    copy_path_token(arg, src_path, VFS_PATH_MAX, &arg);
    arg = skip_spaces(arg);
    copy_path_token(arg, dst_path, VFS_PATH_MAX, &arg);

    if (src_path[0] == '\0' || dst_path[0] == '\0') {
        console_puts("Usage: decompress <src> <dst>\n");
        return;
    }

    size_t decompressed_size = 0;
    if (vfs_decompress_file(src_path, dst_path, &decompressed_size) != 0) {
        console_puts("Decompress failed: ");
        console_puts(src_path);
        console_puts("\n");
        return;
    }

    console_puts("Decompressed ");
    console_puts(src_path);
    console_puts(" to ");
    console_puts(dst_path);
    console_puts(" (");
    console_put_dec(decompressed_size);
    console_puts("B)\n");
}

static void run_mkdir(const char *arg) {
    arg = skip_spaces(arg);
    if (*arg == '\0') {
        console_puts("Usage: mkdir <path>\n");
        return;
    }
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return;
    }

    if (vfs_mkdir(arg) != 0) {
        console_puts("Create directory failed: ");
        console_puts(arg);
        console_puts("\n");
        return;
    }

    console_puts("Created directory ");
    console_puts(arg);
    console_puts("\n");
}

static void run_rmdir(const char *arg) {
    arg = skip_spaces(arg);
    if (*arg == '\0') {
        console_puts("Usage: rmdir [-r] <path>\n");
        return;
    }
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return;
    }

    int recursive = 0;
    if (arg[0] == '-' && arg[1] == 'r' && (arg[2] == '\0' || arg[2] == ' ')) {
        recursive = 1;
        arg = skip_spaces(arg + 2);
    }
    if (*arg == '\0') {
        console_puts("Usage: rmdir [-r] <path>\n");
        return;
    }

    if (vfs_rmdir(arg, recursive) != 0) {
        console_puts("Remove directory failed: ");
        console_puts(arg);
        console_puts("\n");
        return;
    }

    console_puts("Removed directory ");
    console_puts(arg);
    console_puts("\n");
}

static void run_cd(const char *arg) {
    arg = skip_spaces(arg);
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return;
    }

    const char *path = (*arg == '\0') ? "/" : arg;
    if (vfs_chdir(path) != 0) {
        console_puts("Directory not found: ");
        console_puts(path);
        console_puts("\n");
        return;
    }

    console_puts(vfs_getcwd());
    console_puts("\n");
}

static void run_pwd(void) {
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return;
    }

    console_puts(vfs_getcwd());
    console_puts("\n");
}

static void execute_command(const char *cmd) {
    if (*cmd == '\0') {
        return;
    }

    if (str_equals(cmd, "help")) {
        console_puts("Commands: help, uptime, ticks, meminfo, pci, disks, readtest, ls, stat, cat, write, append, truncate, rm, cp, mv, mkdir, rmdir, cd, pwd, df, compress, decompress, clear\n");
    } else if (str_equals(cmd, "uptime")) {
        uint64_t ticks = pit_get_ticks();
        uint32_t freq = pit_get_frequency();
        uint64_t seconds = (freq > 0U) ? (ticks / freq) : 0U;
        console_put_dec(seconds);
        console_puts("s\n");
    } else if (str_equals(cmd, "ticks")) {
        console_put_dec(pit_get_ticks());
        console_puts("\n");
    } else if (str_equals(cmd, "meminfo")) {
        struct pmm_stats stats = pmm_get_stats();
        console_puts("Total pages: ");
        console_put_dec(stats.total_pages);
        console_puts(" Free pages: ");
        console_put_dec(stats.free_pages);
        console_puts("\n");
    } else if (str_equals(cmd, "pci")) {
        print_pci_devices();
    } else if (str_equals(cmd, "disks")) {
        print_disks();
    } else if (str_equals(cmd, "readtest")) {
        run_readtest();
    } else if (str_equals(cmd, "ls")) {
        run_ls();
    } else if (str_starts_with(cmd, "stat")) {
        run_stat(cmd + 4);
    } else if (str_starts_with(cmd, "cat")) {
        run_cat(cmd + 3);
    } else if (str_starts_with(cmd, "write")) {
        run_write(cmd + 5);
    } else if (str_starts_with(cmd, "append")) {
        run_append(cmd + 6);
    } else if (str_starts_with(cmd, "truncate")) {
        run_truncate(cmd + 8);
    } else if (str_equals(cmd, "cp") || str_starts_with(cmd, "cp ")) {
        run_cp(cmd + 2);
    } else if (str_equals(cmd, "mv") || str_starts_with(cmd, "mv ")) {
        run_mv(cmd + 2);
    } else if (str_starts_with(cmd, "mkdir")) {
        run_mkdir(cmd + 5);
    } else if (str_starts_with(cmd, "rmdir")) {
        run_rmdir(cmd + 5);
    } else if (str_starts_with(cmd, "rm")) {
        run_rm(cmd + 2);
    } else if (str_equals(cmd, "cd") || str_starts_with(cmd, "cd ")) {
        run_cd(cmd + 2);
    } else if (str_equals(cmd, "pwd")) {
        run_pwd();
    } else if (str_equals(cmd, "df")) {
        run_df();
    } else if (str_equals(cmd, "compress") || str_starts_with(cmd, "compress ")) {
        run_compress(cmd + 8);
    } else if (str_equals(cmd, "decompress") || str_starts_with(cmd, "decompress ")) {
        run_decompress(cmd + 10);
    } else if (str_equals(cmd, "clear")) {
        console_init(0xE6EDF3U, 0x141820U);
    } else {
        console_puts("Unknown command: ");
        console_puts(cmd);
        console_puts("\n");
    }
}

void shell_init(void) {
    line_length = 0;
    line_buffer[0] = '\0';
    print_prompt();
}

void shell_handle_char(char c) {
    if (c == '\n' || c == '\r') {
        console_putc('\n');
        line_buffer[line_length] = '\0';
        execute_command(line_buffer);
        line_length = 0;
        line_buffer[0] = '\0';
        print_prompt();
        return;
    }

    if (c == '\b') {
        if (line_length > 0U) {
            line_length--;
            line_buffer[line_length] = '\0';
            console_putc('\b');
        }
        return;
    }

    if (line_length + 1U < SHELL_LINE_MAX) {
        line_buffer[line_length++] = c;
        line_buffer[line_length] = '\0';
        console_putc(c);
    }
}
