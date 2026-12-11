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
#define SHELL_STAGE_MAX 128U
#define SHELL_HISTORY_MAX 16U
#define SHELL_ENV_MAX 16U
#define SHELL_ENV_NAME_MAX 32U
#define SHELL_ENV_VAL_MAX 64U
#define SHELL_EXPAND_MAX 512U
#define SHELL_EXECUTE_DEPTH_MAX 48U

enum chain_op {
    CHAIN_END = 0,
    CHAIN_SEQ = 1,
    CHAIN_AND = 2
};

enum entry_filter_mode {
    FILTER_ALL = 0,
    FILTER_FILE = 1,
    FILTER_DIR = 2
};

enum entry_sort_mode {
    SORT_NONE = 0,
    SORT_NAME = 1,
    SORT_SIZE = 2
};

struct list_options {
    enum entry_filter_mode filter;
    enum entry_sort_mode sort;
    char prefix[VFS_NAME_MAX];
};

struct find_options {
    enum entry_filter_mode filter;
    char name_substr[VFS_NAME_MAX];
};

struct shell_env_entry {
    char name[SHELL_ENV_NAME_MAX];
    char value[SHELL_ENV_VAL_MAX];
    int active;
};

static char line_buffer[SHELL_LINE_MAX];
static unsigned int line_length = 0;

static char history_entries[SHELL_HISTORY_MAX][SHELL_LINE_MAX];
static size_t history_count = 0;

static struct shell_env_entry env_table[SHELL_ENV_MAX];
static unsigned int execute_depth = 0;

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

static int str_contains(const char *haystack, const char *needle) {
    if (*needle == '\0') {
        return 1;
    }
    for (size_t i = 0; haystack[i] != '\0'; i++) {
        size_t j = 0;
        while (needle[j] != '\0' && haystack[i + j] == needle[j]) {
            j++;
        }
        if (needle[j] == '\0') {
            return 1;
        }
    }
    return 0;
}

static size_t str_len(const char *s) {
    size_t n = 0;
    while (s[n] != '\0') {
        n++;
    }
    return n;
}

static void copy_str(char *dst, const char *src, size_t cap) {
    if (cap == 0) {
        return;
    }
    size_t i = 0;
    while (i + 1U < cap && src[i] != '\0') {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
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

static int is_var_char(char c) {
    return (c >= 'A' && c <= 'Z') ||
           (c >= 'a' && c <= 'z') ||
           (c >= '0' && c <= '9') ||
           c == '_';
}

int shell_set_var(const char *name, const char *value) {
    if (name == 0 || *name == '\0' || value == 0) {
        return -1;
    }
    for (size_t i = 0; name[i] != '\0'; i++) {
        if (!is_var_char(name[i]) || (i == 0 && name[i] >= '0' && name[i] <= '9')) {
            return -1;
        }
    }

    size_t free_idx = SHELL_ENV_MAX;
    for (size_t i = 0; i < SHELL_ENV_MAX; i++) {
        if (env_table[i].active && str_equals(env_table[i].name, name)) {
            copy_str(env_table[i].value, value, sizeof(env_table[i].value));
            return 0;
        }
        if (!env_table[i].active && free_idx == SHELL_ENV_MAX) {
            free_idx = i;
        }
    }

    if (free_idx == SHELL_ENV_MAX) {
        return -1;
    }

    copy_str(env_table[free_idx].name, name, sizeof(env_table[free_idx].name));
    copy_str(env_table[free_idx].value, value, sizeof(env_table[free_idx].value));
    env_table[free_idx].active = 1;
    return 0;
}

const char *shell_get_var(const char *name) {
    if (name == 0 || *name == '\0') {
        return 0;
    }
    for (size_t i = 0; i < SHELL_ENV_MAX; i++) {
        if (env_table[i].active && str_equals(env_table[i].name, name)) {
            return env_table[i].value;
        }
    }
    return 0;
}

static void expand_vars(const char *src, char *dst, size_t cap) {
    if (cap == 0) {
        return;
    }
    if (src == 0) {
        dst[0] = '\0';
        return;
    }

    size_t out = 0;
    while (*src != '\0' && out + 1U < cap) {
        if (*src != '$') {
            dst[out++] = *src++;
            continue;
        }

        src++;
        if (*src == '$') {
            dst[out++] = '$';
            src++;
            continue;
        }

        int braced = 0;
        if (*src == '{') {
            braced = 1;
            src++;
        }

        if (!is_var_char(*src) || (*src >= '0' && *src <= '9')) {
            dst[out++] = '$';
            if (braced && out + 1U < cap) {
                dst[out++] = '{';
            }
            continue;
        }

        char name[SHELL_ENV_NAME_MAX];
        size_t nlen = 0;
        int too_long = 0;
        while (is_var_char(*src)) {
            if (nlen + 1U < sizeof(name)) {
                name[nlen++] = *src;
            } else {
                too_long = 1;
            }
            src++;
        }
        name[nlen] = '\0';
        if (braced && *src == '}') {
            src++;
        }

        const char *val = too_long ? 0 : shell_get_var(name);
        if (val == 0) {
            val = "";
        }
        while (*val != '\0' && out + 1U < cap) {
            dst[out++] = *val++;
        }
    }
    dst[out] = '\0';
}

static int is_blank_line(const char *s) {
    if (s == 0) {
        return 1;
    }
    while (*s == ' ') {
        s++;
    }
    return *s == '\0';
}

static void history_add(const char *line) {
    if (line == 0 || is_blank_line(line)) {
        return;
    }
    if (history_count == SHELL_HISTORY_MAX) {
        for (size_t i = 1; i < SHELL_HISTORY_MAX; i++) {
            copy_str(history_entries[i - 1U], history_entries[i], SHELL_LINE_MAX);
        }
        history_count--;
    }
    copy_str(history_entries[history_count], line, SHELL_LINE_MAX);
    history_count++;
}

static int resolve_history_recall(const char *line, char *out, size_t cap) {
    const char *p = line;
    while (*p == ' ') {
        p++;
    }
    if (p[0] != '!') {
        copy_str(out, line, cap);
        return 0;
    }

    if (p[1] == '!') {
        const char *rest = p + 2;
        while (*rest == ' ') {
            rest++;
        }
        if (*rest != '\0' || history_count == 0) {
            return -1;
        }
        copy_str(out, history_entries[history_count - 1U], cap);
        return 1;
    }

    if (p[1] >= '0' && p[1] <= '9') {
        size_t idx = 0;
        const char *q = p + 1;
        while (*q >= '0' && *q <= '9') {
            idx = (idx * 10U) + (size_t)(*q - '0');
            q++;
        }
        while (*q == ' ') {
            q++;
        }
        if (*q != '\0' || idx == 0 || idx > history_count) {
            return -1;
        }
        copy_str(out, history_entries[idx - 1U], cap);
        return 1;
    }

    if (p[1] == '\0') {
        return -1;
    }

    const char *prefix = p + 1;
    size_t prefix_len = 0;
    while (prefix[prefix_len] != '\0' && prefix[prefix_len] != ' ') {
        prefix_len++;
    }
    if (prefix_len == 0) {
        return -1;
    }
    for (size_t i = history_count; i > 0; i--) {
        const char *entry = history_entries[i - 1U];
        size_t k = 0;
        while (k < prefix_len && entry[k] == prefix[k]) {
            k++;
        }
        if (k == prefix_len) {
            copy_str(out, entry, cap);
            return 1;
        }
    }
    return -1;
}

static const char *next_token(const char *p, char *out_tok, size_t out_cap) {
    while (*p == ' ') {
        p++;
    }
    size_t len = 0;
    while (*p != '\0' && *p != ' ') {
        if (len + 1U < out_cap) {
            out_tok[len++] = *p;
        }
        p++;
    }
    out_tok[len] = '\0';
    while (*p == ' ') {
        p++;
    }
    return p;
}

static const char *next_chain_stage(const char *cursor, char *out_stage, size_t cap, enum chain_op *out_op) {
    while (*cursor == ' ') {
        cursor++;
    }
    if (*cursor == '\0') {
        out_stage[0] = '\0';
        *out_op = CHAIN_END;
        return cursor;
    }

    size_t pos = 0;
    enum chain_op op = CHAIN_END;

    while (*cursor != '\0') {
        if (*cursor == ';') {
            op = CHAIN_SEQ;
            cursor++;
            break;
        }
        if (cursor[0] == '&' && cursor[1] == '&') {
            op = CHAIN_AND;
            cursor += 2;
            break;
        }
        if (pos + 1U < cap) {
            out_stage[pos++] = *cursor;
        }
        cursor++;
    }

    while (pos > 0 && out_stage[pos - 1U] == ' ') {
        pos--;
    }
    out_stage[pos] = '\0';
    *out_op = op;
    return cursor;
}

static void print_prompt(void) {
    console_puts("> ");
}

static void print_hex_byte(uint8_t byte) {
    static const char hex_chars[] = "0123456789ABCDEF";
    console_putc(hex_chars[(byte >> 4) & 0x0FU]);
    console_putc(hex_chars[byte & 0x0FU]);
}

static int print_pci_devices(void) {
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
    return 0;
}

static int print_disks(void) {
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
    return 0;
}

static int run_readtest(void) {
    if (block_get_count() == 0) {
        console_puts("No block device available.\n");
        return -1;
    }

    uint8_t sector[BLOCK_SECTOR_SIZE];
    for (size_t i = 0; i < BLOCK_SECTOR_SIZE; i++) {
        sector[i] = 0;
    }

    if (block_read_sectors(0, 0, 1, sector) != 0) {
        console_puts("Sector 0 read failed.\n");
        return -1;
    }

    const struct block_device *dev = block_get_device(0);
    console_puts(dev->name);
    console_puts(" sector 0:");
    for (size_t i = 0; i < 16U; i++) {
        console_putc(' ');
        print_hex_byte(sector[i]);
    }
    console_puts("\n");
    return 0;
}

static int matches_filter(const struct vfs_file_info *info, enum entry_filter_mode mode) {
    if (mode == FILTER_FILE) {
        return info->type == VFS_TYPE_FILE;
    }
    if (mode == FILTER_DIR) {
        return info->type == VFS_TYPE_DIR;
    }
    return 1;
}

static int should_swap_entries(const struct vfs_file_info *a, const struct vfs_file_info *b, enum entry_sort_mode sort) {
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

static int parse_list_options(const char *arg, struct list_options *opts) {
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

static int run_ls(const char *arg) {
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return -1;
    }

    struct list_options opts;
    if (parse_list_options(arg, &opts) != 0) {
        console_puts("Usage: ls [--type=file|dir|all] [--sort=name|size] [--prefix=<str>]\n");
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

    console_puts("Entries: ");
    console_put_dec(kept);
    console_puts("\n");

    for (size_t i = 0; i < kept; i++) {
        if (items[i].type == VFS_TYPE_DIR) {
            console_puts("  ");
            console_puts(items[i].name);
            console_puts("/\n");
        } else {
            console_puts("  ");
            console_puts(items[i].name);
            console_puts(" ");
            console_put_dec(items[i].size);
            console_puts("B");
            if ((items[i].flags & VFS_FLAG_COMPRESSED) != 0) {
                console_puts(" [RLE]");
            }
            console_puts("\n");
        }
    }
    return 0;
}

static int run_find(const char *arg) {
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return -1;
    }

    struct find_options opts;
    opts.filter = FILTER_ALL;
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
                console_puts("Usage: find [--name=<str>] [--type=file|dir|all]\n");
                return -1;
            }
        } else if (str_starts_with(tok, "--name=")) {
            copy_str(opts.name_substr, tok + 7, sizeof(opts.name_substr));
        } else {
            console_puts("Usage: find [--name=<str>] [--type=file|dir|all]\n");
            return -1;
        }
    }

    size_t count = vfs_entry_count();
    size_t matches = 0;
    for (size_t i = 0; i < count; i++) {
        struct vfs_file_info info;
        if (vfs_get_entry(i, &info) != 0) {
            continue;
        }
        if (!matches_filter(&info, opts.filter)) {
            continue;
        }
        if (opts.name_substr[0] != '\0' && !str_contains(info.name, opts.name_substr)) {
            continue;
        }
        console_puts("  ");
        console_puts(vfs_getcwd());
        if (!str_equals(vfs_getcwd(), "/")) {
            console_puts("/");
        }
        console_puts(info.name);
        if (info.type == VFS_TYPE_DIR) {
            console_puts("/\n");
        } else {
            console_puts(" (");
            console_put_dec(info.size);
            console_puts("B)\n");
        }
        matches++;
    }

    console_puts("Matches: ");
    console_put_dec(matches);
    console_puts("\n");
    return 0;
}

static int execute_single_command(const char *cmd);
static int execute_chain(const char *line);

int shell_execute_line(const char *line);

static int run_repeat(const char *arg) {
    char tok[64];
    size_t count = 0;
    const char *cur = arg;

    while (*cur == ' ') {
        cur++;
    }
    if (!str_starts_with(cur, "--count=")) {
        console_puts("Usage: repeat --count=<n> <command>\n");
        return -1;
    }

    cur = next_token(cur, tok, sizeof(tok));
    if (parse_size_dec(tok + 8, &count) != 0 || count == 0 || count > 32U) {
        console_puts("Usage: repeat --count=<1..32> <command>\n");
        return -1;
    }

    while (*cur == ' ') {
        cur++;
    }
    if (*cur == '\0') {
        console_puts("Usage: repeat --count=<1..32> <command>\n");
        return -1;
    }

    int last_status = 0;
    for (size_t i = 0; i < count; i++) {
        last_status = shell_execute_line(cur);
    }
    return last_status;
}

static int run_stat(const char *arg) {
    char target[VFS_PATH_MAX];
    (void)next_token(arg, target, sizeof(target));
    if (target[0] == '\0') {
        console_puts("Usage: stat <name>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return -1;
    }

    struct vfs_file_info info;
    if (vfs_stat(target, &info) != 0) {
        console_puts("Entry not found: ");
        console_puts(target);
        console_puts("\n");
        return -1;
    }

    console_puts("name=");
    console_puts(info.name);
    console_puts(" type=");
    console_puts((info.type == VFS_TYPE_DIR) ? "dir" : "file");
    console_puts(" size=");
    console_put_dec(info.size);
    console_puts(" sector=");
    console_put_dec(info.start_sector);
    console_puts(" flags=");
    console_put_dec(info.flags);
    console_puts("\n");
    return 0;
}

static int run_cat(const char *arg) {
    char target[VFS_PATH_MAX];
    (void)next_token(arg, target, sizeof(target));
    if (target[0] == '\0') {
        console_puts("Usage: cat <filename>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return -1;
    }

    char buf[SHELL_CAT_BUF_MAX];
    size_t read_bytes = 0;
    if (vfs_read_file(target, buf, SHELL_CAT_BUF_MAX - 1U, &read_bytes) != 0) {
        console_puts("File not found: ");
        console_puts(target);
        console_puts("\n");
        return -1;
    }

    buf[read_bytes] = '\0';
    console_puts(buf);
    if (read_bytes == 0 || buf[read_bytes - 1U] != '\n') {
        console_puts("\n");
    }
    return 0;
}

static int run_write(const char *arg) {
    char filename[VFS_PATH_MAX];
    const char *rest = next_token(arg, filename, sizeof(filename));
    if (filename[0] == '\0') {
        console_puts("Usage: write <filename> <text>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return -1;
    }

    size_t content_len = str_len(rest);
    if (vfs_write_file(filename, rest, content_len) != 0) {
        console_puts("Write failed: ");
        console_puts(filename);
        console_puts("\n");
        return -1;
    }

    console_puts("Wrote ");
    console_put_dec(content_len);
    console_puts("B to ");
    console_puts(filename);
    console_puts("\n");
    return 0;
}

static int run_append(const char *arg) {
    char filename[VFS_PATH_MAX];
    const char *rest = next_token(arg, filename, sizeof(filename));
    if (filename[0] == '\0') {
        console_puts("Usage: append <filename> <text>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return -1;
    }

    size_t content_len = str_len(rest);
    if (vfs_append_file(filename, rest, content_len) != 0) {
        console_puts("Append failed: ");
        console_puts(filename);
        console_puts("\n");
        return -1;
    }

    console_puts("Appended ");
    console_put_dec(content_len);
    console_puts("B to ");
    console_puts(filename);
    console_puts("\n");
    return 0;
}

static int run_truncate(const char *arg) {
    char filename[VFS_PATH_MAX];
    char size_str[32];
    const char *rest = next_token(arg, filename, sizeof(filename));
    (void)next_token(rest, size_str, sizeof(size_str));

    if (filename[0] == '\0' || size_str[0] == '\0') {
        console_puts("Usage: truncate <filename> <bytes>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return -1;
    }

    size_t new_size = 0;
    if (parse_size_dec(size_str, &new_size) != 0) {
        console_puts("Usage: truncate <filename> <bytes>\n");
        return -1;
    }

    if (vfs_truncate_file(filename, new_size) != 0) {
        console_puts("Truncate failed: ");
        console_puts(filename);
        console_puts("\n");
        return -1;
    }

    console_puts("Truncated ");
    console_puts(filename);
    console_puts(" to ");
    console_put_dec(new_size);
    console_puts("B\n");
    return 0;
}

static int run_rm(const char *arg) {
    char opt[16];
    char target[VFS_PATH_MAX];
    const char *rest = next_token(arg, opt, sizeof(opt));
    if (opt[0] == '\0') {
        console_puts("Usage: rm [-r] <name>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return -1;
    }

    if (str_equals(opt, "-r")) {
        (void)next_token(rest, target, sizeof(target));
        if (target[0] == '\0') {
            console_puts("Usage: rm -r <dir>\n");
            return -1;
        }
        if (vfs_rmdir(target, 1) != 0) {
            console_puts("Remove failed: ");
            console_puts(target);
            console_puts("\n");
            return -1;
        }
        console_puts("Removed recursively ");
        console_puts(target);
        console_puts("\n");
        return 0;
    }

    if (vfs_delete_file(opt) != 0) {
        console_puts("Remove failed: ");
        console_puts(opt);
        console_puts("\n");
        return -1;
    }

    console_puts("Removed ");
    console_puts(opt);
    console_puts("\n");
    return 0;
}

static int run_cp(const char *arg) {
    char src_path[VFS_PATH_MAX];
    char dst_path[VFS_PATH_MAX];
    const char *rest = next_token(arg, src_path, sizeof(src_path));
    (void)next_token(rest, dst_path, sizeof(dst_path));

    if (src_path[0] == '\0' || dst_path[0] == '\0') {
        console_puts("Usage: cp <src> <dst>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return -1;
    }
    if (vfs_copy_file(src_path, dst_path) != 0) {
        console_puts("Copy failed: ");
        console_puts(src_path);
        console_puts(" -> ");
        console_puts(dst_path);
        console_puts("\n");
        return -1;
    }

    console_puts("Copied ");
    console_puts(src_path);
    console_puts(" -> ");
    console_puts(dst_path);
    console_puts("\n");
    return 0;
}

static int run_mv(const char *arg) {
    char src_path[VFS_PATH_MAX];
    char dst_path[VFS_PATH_MAX];
    const char *rest = next_token(arg, src_path, sizeof(src_path));
    (void)next_token(rest, dst_path, sizeof(dst_path));

    if (src_path[0] == '\0' || dst_path[0] == '\0') {
        console_puts("Usage: mv <src> <dst>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return -1;
    }
    if (vfs_rename_file(src_path, dst_path) != 0) {
        console_puts("Move failed: ");
        console_puts(src_path);
        console_puts(" -> ");
        console_puts(dst_path);
        console_puts("\n");
        return -1;
    }

    console_puts("Moved ");
    console_puts(src_path);
    console_puts(" -> ");
    console_puts(dst_path);
    console_puts("\n");
    return 0;
}

static int run_compress(const char *arg) {
    char src_path[VFS_PATH_MAX];
    char dst_path[VFS_PATH_MAX];
    const char *rest = next_token(arg, src_path, sizeof(src_path));
    (void)next_token(rest, dst_path, sizeof(dst_path));

    if (src_path[0] == '\0' || dst_path[0] == '\0') {
        console_puts("Usage: compress <src> <dst>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return -1;
    }

    size_t comp_size = 0;
    if (vfs_compress_file(src_path, dst_path, &comp_size) != 0) {
        console_puts("Compress failed: ");
        console_puts(src_path);
        console_puts("\n");
        return -1;
    }

    console_puts("Compressed ");
    console_puts(src_path);
    console_puts(" -> ");
    console_puts(dst_path);
    console_puts(" (");
    console_put_dec(comp_size);
    console_puts("B)\n");
    return 0;
}

static int run_decompress(const char *arg) {
    char src_path[VFS_PATH_MAX];
    char dst_path[VFS_PATH_MAX];
    const char *rest = next_token(arg, src_path, sizeof(src_path));
    (void)next_token(rest, dst_path, sizeof(dst_path));

    if (src_path[0] == '\0' || dst_path[0] == '\0') {
        console_puts("Usage: decompress <src> <dst>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return -1;
    }

    size_t raw_size = 0;
    if (vfs_decompress_file(src_path, dst_path, &raw_size) != 0) {
        console_puts("Decompress failed: ");
        console_puts(src_path);
        console_puts("\n");
        return -1;
    }

    console_puts("Decompressed ");
    console_puts(src_path);
    console_puts(" -> ");
    console_puts(dst_path);
    console_puts(" (");
    console_put_dec(raw_size);
    console_puts("B)\n");
    return 0;
}

static int run_mkdir(const char *arg) {
    char target[VFS_PATH_MAX];
    (void)next_token(arg, target, sizeof(target));
    if (target[0] == '\0') {
        console_puts("Usage: mkdir <dir>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return -1;
    }
    if (vfs_mkdir(target) != 0) {
        console_puts("Mkdir failed: ");
        console_puts(target);
        console_puts("\n");
        return -1;
    }
    console_puts("Created directory ");
    console_puts(target);
    console_puts("\n");
    return 0;
}

static int run_rmdir(const char *arg) {
    char opt[16];
    char target[VFS_PATH_MAX];
    const char *rest = next_token(arg, opt, sizeof(opt));
    if (opt[0] == '\0') {
        console_puts("Usage: rmdir [-r] <dir>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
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
        console_puts("Usage: rmdir [-r] <dir>\n");
        return -1;
    }

    if (vfs_rmdir(dir_arg, recursive) != 0) {
        console_puts("Rmdir failed: ");
        console_puts(dir_arg);
        console_puts("\n");
        return -1;
    }
    console_puts("Removed directory ");
    console_puts(dir_arg);
    console_puts("\n");
    return 0;
}

static int run_cd(const char *arg) {
    char target[VFS_PATH_MAX];
    (void)next_token(arg, target, sizeof(target));
    if (target[0] == '\0') {
        target[0] = '/';
        target[1] = '\0';
    }
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return -1;
    }
    if (vfs_chdir(target) != 0) {
        console_puts("Directory not found: ");
        console_puts(target);
        console_puts("\n");
        return -1;
    }
    return 0;
}

static int run_pwd(void) {
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return -1;
    }
    console_puts(vfs_getcwd());
    console_puts("\n");
    return 0;
}

static int run_df(void) {
    if (!vfs_is_mounted()) {
        console_puts("Filesystem not mounted.\n");
        return -1;
    }

    struct vfs_usage_info usage;
    if (vfs_get_usage(&usage) != 0) {
        console_puts("Usage query failed.\n");
        return -1;
    }

    console_puts("entries=");
    console_put_dec(usage.used_entries);
    console_puts("/");
    console_put_dec(usage.max_entries);
    console_puts(" sectors=");
    console_put_dec(usage.allocated_sectors);
    console_puts(" bytes=");
    console_put_dec(usage.total_file_bytes);
    console_puts("\n");
    return 0;
}

static int run_history(const char *arg) {
    char tok[16];
    const char *cur = arg;
    while (*cur == ' ') {
        cur++;
    }
    if (*cur == '\0') {
        for (size_t i = 0; i < history_count; i++) {
            console_put_dec(i + 1U);
            console_puts("  ");
            console_puts(history_entries[i]);
            console_puts("\n");
        }
        return 0;
    }

    (void)next_token(cur, tok, sizeof(tok));
    size_t idx = 0;
    if (parse_size_dec(tok, &idx) != 0 || idx == 0 || idx > history_count) {
        console_puts("History entry not found.\n");
        return -1;
    }
    return shell_execute_line(history_entries[idx - 1U]);
}

static int run_env(void) {
    for (size_t i = 0; i < SHELL_ENV_MAX; i++) {
        if (!env_table[i].active) {
            continue;
        }
        console_puts(env_table[i].name);
        console_puts("=");
        console_puts(env_table[i].value);
        console_puts("\n");
    }
    return 0;
}

static int run_set(const char *arg) {
    const char *cur = arg;
    while (*cur == ' ') {
        cur++;
    }
    if (*cur == '\0') {
        return run_env();
    }

    char name[SHELL_ENV_NAME_MAX];
    size_t nlen = 0;
    while (*cur != '\0' && *cur != ' ' && *cur != '=') {
        if (nlen + 1U < sizeof(name)) {
            name[nlen++] = *cur;
        }
        cur++;
    }
    name[nlen] = '\0';
    if (name[0] == '\0') {
        console_puts("Usage: set <name>=<value>\n");
        return -1;
    }

    if (*cur == '=') {
        cur++;
        if (shell_set_var(name, cur) != 0) {
            console_puts("Set failed: ");
            console_puts(name);
            console_puts("\n");
            return -1;
        }
        return 0;
    }

    while (*cur == ' ') {
        cur++;
    }
    if (*cur == '\0') {
        const char *val = shell_get_var(name);
        if (val == 0) {
            console_puts("Variable not found: ");
            console_puts(name);
            console_puts("\n");
            return -1;
        }
        console_puts(name);
        console_puts("=");
        console_puts(val);
        console_puts("\n");
        return 0;
    }

    if (shell_set_var(name, cur) != 0) {
        console_puts("Set failed: ");
        console_puts(name);
        console_puts("\n");
        return -1;
    }
    return 0;
}

static int execute_single_command(const char *cmd) {
    while (*cmd == ' ') {
        cmd++;
    }
    if (*cmd == '\0') {
        return 0;
    }

    if (str_equals(cmd, "help")) {
        console_puts("Commands: help, uptime, ticks, meminfo, pci, disks, readtest, ls, find, repeat, history, set, env, stat, cat, write, append, truncate, rm, cp, mv, compress, decompress, mkdir, rmdir, cd, pwd, df, clear\n");
        return 0;
    }
    if (str_equals(cmd, "uptime")) {
        uint64_t ticks = pit_get_ticks();
        uint32_t freq = pit_get_frequency();
        uint64_t seconds = (freq > 0U) ? (ticks / freq) : 0U;
        console_put_dec(seconds);
        console_puts("s\n");
        return 0;
    }
    if (str_equals(cmd, "ticks")) {
        console_put_dec(pit_get_ticks());
        console_puts("\n");
        return 0;
    }
    if (str_equals(cmd, "meminfo")) {
        struct pmm_stats stats = pmm_get_stats();
        console_puts("Total pages: ");
        console_put_dec(stats.total_pages);
        console_puts(" Free pages: ");
        console_put_dec(stats.free_pages);
        console_puts("\n");
        return 0;
    }
    if (str_equals(cmd, "pci")) {
        return print_pci_devices();
    }
    if (str_equals(cmd, "disks")) {
        return print_disks();
    }
    if (str_equals(cmd, "readtest")) {
        return run_readtest();
    }
    if (str_equals(cmd, "ls") || str_starts_with(cmd, "ls ")) {
        return run_ls(cmd + 2);
    }
    if (str_equals(cmd, "find") || str_starts_with(cmd, "find ")) {
        return run_find(cmd + 4);
    }
    if (str_starts_with(cmd, "repeat ")) {
        return run_repeat(cmd + 7);
    }
    if (str_equals(cmd, "history") || str_starts_with(cmd, "history ")) {
        return run_history(cmd + 7);
    }
    if (str_equals(cmd, "set") || str_starts_with(cmd, "set ")) {
        return run_set(cmd + 3);
    }
    if (str_equals(cmd, "env")) {
        return run_env();
    }
    if (str_starts_with(cmd, "stat ")) {
        return run_stat(cmd + 5);
    }
    if (str_starts_with(cmd, "cat ")) {
        return run_cat(cmd + 4);
    }
    if (str_starts_with(cmd, "write ")) {
        return run_write(cmd + 6);
    }
    if (str_starts_with(cmd, "append ")) {
        return run_append(cmd + 7);
    }
    if (str_starts_with(cmd, "truncate ")) {
        return run_truncate(cmd + 9);
    }
    if (str_starts_with(cmd, "rm ")) {
        return run_rm(cmd + 3);
    }
    if (str_starts_with(cmd, "cp ")) {
        return run_cp(cmd + 3);
    }
    if (str_starts_with(cmd, "mv ")) {
        return run_mv(cmd + 3);
    }
    if (str_starts_with(cmd, "compress ")) {
        return run_compress(cmd + 9);
    }
    if (str_starts_with(cmd, "decompress ")) {
        return run_decompress(cmd + 11);
    }
    if (str_starts_with(cmd, "mkdir ")) {
        return run_mkdir(cmd + 6);
    }
    if (str_starts_with(cmd, "rmdir ")) {
        return run_rmdir(cmd + 6);
    }
    if (str_equals(cmd, "cd") || str_starts_with(cmd, "cd ")) {
        return run_cd(cmd + 2);
    }
    if (str_equals(cmd, "pwd")) {
        return run_pwd();
    }
    if (str_equals(cmd, "df")) {
        return run_df();
    }
    if (str_equals(cmd, "clear")) {
        console_init(0xE6EDF3U, 0x141820U);
        return 0;
    }

    console_puts("Unknown command: ");
    console_puts(cmd);
    console_puts("\n");
    return -1;
}

static int execute_chain(const char *line) {
    if (line == 0 || *line == '\0') {
        return 0;
    }

    char stage[SHELL_STAGE_MAX];
    enum chain_op op = CHAIN_END;
    const char *cursor = line;
    int last_status = 0;
    int skip_next_if_and = 0;

    while (*cursor != '\0') {
        cursor = next_chain_stage(cursor, stage, sizeof(stage), &op);
        if (stage[0] == '\0') {
            if (op == CHAIN_END) {
                break;
            }
            continue;
        }

        if (!skip_next_if_and) {
            last_status = execute_single_command(stage);
        } else {
            skip_next_if_and = 0;
        }

        if (op == CHAIN_AND && last_status != 0) {
            skip_next_if_and = 1;
        } else if (op == CHAIN_SEQ) {
            skip_next_if_and = 0;
        }
    }

    return last_status;
}

int shell_execute_line(const char *line) {
    if (line == 0 || *line == '\0') {
        return 0;
    }
    if (execute_depth >= SHELL_EXECUTE_DEPTH_MAX) {
        return -1;
    }

    execute_depth++;

    char recalled[SHELL_LINE_MAX];
    int recall = resolve_history_recall(line, recalled, sizeof(recalled));
    if (recall < 0) {
        console_puts("History entry not found.\n");
        execute_depth--;
        return -1;
    }

    const char *source = (recall > 0) ? recalled : line;
    char expanded[SHELL_EXPAND_MAX];
    expand_vars(source, expanded, sizeof(expanded));
    int status = execute_chain(expanded);
    execute_depth--;
    return status;
}

void shell_init(void) {
    line_length = 0;
    line_buffer[0] = '\0';
    history_count = 0;
    execute_depth = 0;
    for (size_t i = 0; i < SHELL_ENV_MAX; i++) {
        env_table[i].active = 0;
        env_table[i].name[0] = '\0';
        env_table[i].value[0] = '\0';
    }
    print_prompt();
}

void shell_handle_char(char c) {
    if (c == '\n' || c == '\r') {
        console_putc('\n');
        line_buffer[line_length] = '\0';

        char snapshot[SHELL_LINE_MAX];
        char recalled[SHELL_LINE_MAX];
        copy_str(snapshot, line_buffer, sizeof(snapshot));
        int recall = 0;
        if (!is_blank_line(snapshot)) {
            recall = resolve_history_recall(snapshot, recalled, sizeof(recalled));
        }

        (void)shell_execute_line(snapshot);
        if (!is_blank_line(snapshot) && recall >= 0) {
            history_add(recall > 0 ? recalled : snapshot);
        }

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
