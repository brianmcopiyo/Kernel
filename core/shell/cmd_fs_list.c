#include "internal.h"

int matches_filter(const struct vfs_file_info *info, enum entry_filter_mode mode) {
    if (mode == FILTER_FILE) {
        return info->type == VFS_TYPE_FILE;
    }
    if (mode == FILTER_DIR) {
        return info->type == VFS_TYPE_DIR;
    }
    return 1;
}

int should_swap_entries(const struct vfs_file_info *a, const struct vfs_file_info *b, enum entry_sort_mode sort) {
    if (sort == SORT_SIZE) {
        return a->size > b->size;
    }
    if (sort == SORT_NAME) {
        size_t i = 0;
        while (a->name[i] != '\0' && b->name[i] != '\0') {
            if (a->name[i] != b->name[i]) {
                return (uint8_t)a->name[i] > (uint8_t)b->name[i];
            }
            i++;
        }
        return a->name[i] != '\0' && b->name[i] == '\0';
    }
    return 0;
}

int parse_list_options(const char *arg, struct list_options *opts) {
    opts->filter = FILTER_ALL;
    opts->sort = SORT_NONE;
    opts->prefix[0] = '\0';

    char tok[64];
    const char *cur = arg;
    while (*cur != '\0') {
        cur = next_token(cur, tok, sizeof(tok));
        if (tok[0] == '\0') {
            break;
        }
        if (str_starts_with(tok, "--type=")) {
            const char *val = tok + 7;
            if (str_equals(val, "file")) {
                opts->filter = FILTER_FILE;
            } else if (str_equals(val, "dir")) {
                opts->filter = FILTER_DIR;
            } else if (str_equals(val, "all")) {
                opts->filter = FILTER_ALL;
            } else {
                return -1;
            }
        } else if (str_starts_with(tok, "--sort=")) {
            const char *val = tok + 7;
            if (str_equals(val, "name")) {
                opts->sort = SORT_NAME;
            } else if (str_equals(val, "size")) {
                opts->sort = SORT_SIZE;
            } else if (str_equals(val, "none")) {
                opts->sort = SORT_NONE;
            } else {
                return -1;
            }
        } else if (str_starts_with(tok, "--prefix=")) {
            copy_str(opts->prefix, tok + 9, sizeof(opts->prefix));
        } else {
            return -1;
        }
    }
    return 0;
}

int run_ls(const char *arg) {
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }

    struct list_options opts;
    if (parse_list_options(arg, &opts) != 0) {
        shell_emit_puts("Usage: ls [--type=file|dir|all] [--sort=name|size] [--prefix=<str>]\n");
        return -1;
    }

    size_t raw_count = vfs_entry_count();
    struct vfs_file_info items[VFS_MAX_ENTRIES];
    size_t kept = 0;

    for (size_t i = 0; i < raw_count && kept < VFS_MAX_ENTRIES; i++) {
        struct vfs_file_info info;
        if (vfs_get_entry(i, &info) != 0) {
            continue;
        }
        if (!matches_filter(&info, opts.filter)) {
            continue;
        }
        if (opts.prefix[0] != '\0' && !str_starts_with(info.name, opts.prefix)) {
            continue;
        }
        items[kept++] = info;
    }

    if (opts.sort != SORT_NONE) {
        for (size_t i = 0; i < kept; i++) {
            for (size_t j = i + 1U; j < kept; j++) {
                if (should_swap_entries(&items[i], &items[j], opts.sort)) {
                    struct vfs_file_info tmp = items[i];
                    items[i] = items[j];
                    items[j] = tmp;
                }
            }
        }
    }

    shell_emit_flag_puts("Entries: ");
    shell_emit_put_dec(kept);
    shell_emit_puts("\n");

    for (size_t i = 0; i < kept; i++) {
        if (items[i].type == VFS_TYPE_DIR) {
            shell_emit_puts("  ");
            shell_emit_puts(items[i].name);
            shell_emit_flag_puts("/\n");
        } else {
            shell_emit_puts("  ");
            shell_emit_puts(items[i].name);
            shell_emit_puts(" ");
            shell_emit_put_dec(items[i].size);
            shell_emit_flag_puts("B");
            if ((items[i].flags & VFS_FLAG_COMPRESSED) != 0) {
                shell_emit_flag_puts(" [RLE]");
            }
            shell_emit_puts("\n");
        }
    }
    return 0;
}

int run_find(const char *arg) {
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }

    struct find_options opts;
    opts.filter = FILTER_ALL;
    opts.sort = SORT_NONE;
    opts.prefix[0] = '\0';
    opts.name_substr[0] = '\0';

    char tok[64];
    const char *cur = arg;
    while (*cur != '\0') {
        cur = next_token(cur, tok, sizeof(tok));
        if (tok[0] == '\0') {
            break;
        }
        if (str_starts_with(tok, "--type=")) {
            const char *val = tok + 7;
            if (str_equals(val, "file")) {
                opts.filter = FILTER_FILE;
            } else if (str_equals(val, "dir")) {
                opts.filter = FILTER_DIR;
            } else if (str_equals(val, "all")) {
                opts.filter = FILTER_ALL;
            } else {
                shell_emit_puts("Usage: find [--name=<str>] [--type=file|dir|all] [--sort=name|size|none] [--prefix=<str>]\n");
                return -1;
            }
        } else if (str_starts_with(tok, "--sort=")) {
            const char *val = tok + 7;
            if (str_equals(val, "name")) {
                opts.sort = SORT_NAME;
            } else if (str_equals(val, "size")) {
                opts.sort = SORT_SIZE;
            } else if (str_equals(val, "none")) {
                opts.sort = SORT_NONE;
            } else {
                shell_emit_puts("Usage: find [--name=<str>] [--type=file|dir|all] [--sort=name|size|none] [--prefix=<str>]\n");
                return -1;
            }
        } else if (str_starts_with(tok, "--prefix=")) {
            copy_str(opts.prefix, tok + 9, sizeof(opts.prefix));
        } else if (str_starts_with(tok, "--name=")) {
            copy_str(opts.name_substr, tok + 7, sizeof(opts.name_substr));
        } else {
            shell_emit_puts("Usage: find [--name=<str>] [--type=file|dir|all] [--sort=name|size|none] [--prefix=<str>]\n");
            return -1;
        }
    }

    size_t count = vfs_entry_count();
    struct vfs_file_info items[VFS_MAX_ENTRIES];
    size_t matches = 0;
    for (size_t i = 0; i < count && matches < VFS_MAX_ENTRIES; i++) {
        struct vfs_file_info info;
        if (vfs_get_entry(i, &info) != 0) {
            continue;
        }
        if (!matches_filter(&info, opts.filter)) {
            continue;
        }
        if (opts.prefix[0] != '\0' && !str_starts_with(info.name, opts.prefix)) {
            continue;
        }
        if (opts.name_substr[0] != '\0' && !str_contains(info.name, opts.name_substr)) {
            continue;
        }
        items[matches++] = info;
    }

    if (opts.sort != SORT_NONE) {
        for (size_t i = 0; i < matches; i++) {
            for (size_t j = i + 1U; j < matches; j++) {
                if (should_swap_entries(&items[i], &items[j], opts.sort)) {
                    struct vfs_file_info tmp = items[i];
                    items[i] = items[j];
                    items[j] = tmp;
                }
            }
        }
    }

    for (size_t i = 0; i < matches; i++) {
        shell_emit_puts("  ");
        shell_emit_puts(vfs_getcwd());
        if (!str_equals(vfs_getcwd(), "/")) {
            shell_emit_puts("/");
        }
        shell_emit_puts(items[i].name);
        if (items[i].type == VFS_TYPE_DIR) {
            shell_emit_flag_puts("/\n");
        } else {
            shell_emit_flag_puts(" (");
            shell_emit_put_dec(items[i].size);
            shell_emit_flag_puts("B)\n");
        }
    }

    shell_emit_flag_puts("Matches: ");
    shell_emit_put_dec(matches);
    shell_emit_puts("\n");
    return 0;
}
