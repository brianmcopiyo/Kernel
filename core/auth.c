#include "auth.h"
#include <stdint.h>
#include "shell.h"
#include "store.h"
#include "smp.h"
#include "../fs/vfs.h"

static spinlock_t auth_lock;
static auth_user_t user_table[AUTH_MAX_USERS];
static int user_count = 0;
static int current_index = 0;
static int next_uid = 1001;
static auth_perm_entry_t perm_table[AUTH_MAX_PERMS];
static int perm_count = 0;
static int auth_ready_flag = 0;
static int bypass_depth = 0;
static char users_buffer[1024];
static char perms_buffer[4096];

static size_t text_length(const char *s) {
    size_t n = 0;
    while (s != 0 && s[n] != '\0') {
        n++;
    }
    return n;
}

static int text_equal(const char *a, const char *b) {
    if (a == 0 || b == 0) {
        return 0;
    }
    size_t i = 0;
    while (a[i] != '\0' && b[i] != '\0') {
        if (a[i] != b[i]) {
            return 0;
        }
        i++;
    }
    return a[i] == b[i];
}

static int text_starts(const char *s, const char *prefix) {
    if (s == 0 || prefix == 0) {
        return 0;
    }
    size_t i = 0;
    while (prefix[i] != '\0') {
        if (s[i] != prefix[i]) {
            return 0;
        }
        i++;
    }
    return 1;
}

static void text_copy(char *dst, size_t cap, const char *src) {
    if (dst == 0 || cap == 0) {
        return;
    }
    size_t i = 0;
    if (src != 0) {
        while (i + 1U < cap && src[i] != '\0') {
            dst[i] = src[i];
            i++;
        }
    }
    dst[i] = '\0';
}

static void text_append(char *dst, size_t cap, const char *src) {
    size_t cur = text_length(dst);
    if (cur + 1U >= cap || src == 0) {
        return;
    }
    size_t i = 0;
    while (cur + i + 1U < cap && src[i] != '\0') {
        dst[cur + i] = src[i];
        i++;
    }
    dst[cur + i] = '\0';
}

static char ascii_lower(char c) {
    if (c >= 'A' && c <= 'Z') {
        return (char)(c + ('a' - 'A'));
    }
    return c;
}

static int uid_text_ok(const char *s, int *out) {
    int v = 0;
    size_t i = 0;
    if (s == 0 || s[0] == '\0' || out == 0) {
        return 0;
    }
    while (s[i] != '\0' && s[i] != '\r') {
        if (s[i] < '0' || s[i] > '9') {
            return 0;
        }
        if (v > 100000) {
            return 0;
        }
        v = v * 10 + (s[i] - '0');
        i++;
    }
    if (i == 0) {
        return 0;
    }
    *out = v;
    return 1;
}

static void strip_cr(char *s) {
    size_t n;
    if (s == 0) {
        return;
    }
    n = text_length(s);
    while (n > 0 && (s[n - 1U] == '\r' || s[n - 1U] == ' ')) {
        s[--n] = '\0';
    }
}

static int persist_checked(const char *path, const char *data, size_t len) {
    char check[4096];
    size_t got = 0;
    size_t i;
    int attempt;
    if (path == 0 || data == 0 || len >= sizeof(check)) {
        return -1;
    }
    for (attempt = 0; attempt < 2; attempt++) {
        if (vfs_write_file(path, data, len) != 0) {
            continue;
        }
        if (vfs_read_file(path, check, sizeof(check), &got) != 0 || got != len) {
            continue;
        }
        for (i = 0; i < len; i++) {
            if (check[i] != data[i]) {
                break;
            }
        }
        if (i == len) {
            return 0;
        }
    }
    return -1;
}

static uint32_t checksum_bytes(const char *data, size_t len) {
    uint32_t hash = 2166136261U;
    size_t i;
    for (i = 0; i < len; i++) {
        hash ^= (unsigned char)data[i];
        hash *= 16777619U;
    }
    return hash;
}

static size_t append_checksum(char *buf, size_t cap, size_t len) {
    uint32_t sum;
    char digits[12];
    int n = 0;
    const char *prefix = "#checksum ";
    size_t p = 0;
    if (buf == 0 || len + 24U >= cap) {
        return len;
    }
    sum = checksum_bytes(buf, len);
    while (prefix[p] != '\0' && len + 1U < cap) {
        buf[len++] = prefix[p++];
    }
    if (sum == 0U) {
        buf[len++] = '0';
    } else {
        while (sum > 0U && n < 11) {
            digits[n++] = (char)('0' + (sum % 10U));
            sum /= 10U;
        }
        while (n > 0 && len + 1U < cap) {
            buf[len++] = digits[--n];
        }
    }
    if (len + 1U < cap) {
        buf[len++] = '\n';
    }
    buf[len] = '\0';
    return len;
}

static int checksum_valid(const char *data, size_t len) {
    size_t end = len;
    size_t line_start;
    size_t i;
    uint32_t stored = 0;
    uint32_t expect;
    int digits = 0;
    if (data == 0 || len == 0) {
        return 1;
    }
    if (data[end - 1U] == '\n') {
        end--;
    }
    line_start = end;
    while (line_start > 0 && data[line_start - 1U] != '\n') {
        line_start--;
    }
    if (line_start + 10U > len || data[line_start] != '#') {
        return 1;
    }
    if (data[line_start + 1U] != 'c' || data[line_start + 2U] != 'h' ||
        data[line_start + 3U] != 'e' || data[line_start + 4U] != 'c' ||
        data[line_start + 5U] != 'k' || data[line_start + 6U] != 's' ||
        data[line_start + 7U] != 'u' || data[line_start + 8U] != 'm' ||
        data[line_start + 9U] != ' ') {
        return 1;
    }
    for (i = line_start + 10U; i < end; i++) {
        if (data[i] < '0' || data[i] > '9') {
            return 0;
        }
        stored = stored * 10U + (uint32_t)(data[i] - '0');
        digits++;
    }
    if (digits == 0) {
        return 0;
    }
    expect = checksum_bytes(data, line_start);
    return stored == expect ? 1 : 0;
}

static int database_path(const char *norm) {
    return text_equal(norm, "/etc/users.db") ||
           text_equal(norm, "/etc/perms.db") ||
           text_equal(norm, "/apps/registry.db") ||
           text_equal(norm, "/packages.db") ||
           text_equal(norm, "/store/system.next") ||
           text_equal(norm, "/store/staging/kernel.elf") ||
           text_equal(norm, "/boot/kernel.elf");
}

static void lower_copy(char *dst, size_t cap, const char *src) {
    size_t i = 0;
    if (dst == 0 || cap == 0) {
        return;
    }
    if (src != 0) {
        while (i + 1U < cap && src[i] != '\0') {
            dst[i] = ascii_lower(src[i]);
            i++;
        }
    }
    dst[i] = '\0';
}

static int name_valid(const char *name) {
    if (name == 0 || name[0] == '\0') {
        return 0;
    }
    size_t n = 0;
    while (name[n] != '\0') {
        char c = name[n];
        int ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                 (c >= '0' && c <= '9') || c == '_' || c == '-';
        if (!ok) {
            return 0;
        }
        n++;
        if (n + 1U >= AUTH_MAX_NAME) {
            return 0;
        }
    }
    return 1;
}

static void emit_amber(const char *s) {
    if (!shell_is_capturing()) {
        shell_emit_raw_puts("\x1b[38;2;210;153;34m");
    }
    shell_emit_raw_puts(s);
}

static void emit_green(const char *s) {
    if (!shell_is_capturing()) {
        shell_emit_raw_puts("\x1b[38;2;126;231;135m");
    }
    shell_emit_raw_puts(s);
}

static void emit_green_int(int v) {
    if (!shell_is_capturing()) {
        shell_emit_raw_puts("\x1b[38;2;126;231;135m");
    }
    if (v < 0) {
        shell_emit_raw_putc('-');
        v = -v;
    }
    shell_emit_raw_put_dec((unsigned long long)v);
}

static void emit_newline(void) {
    shell_emit_raw_putc('\n');
    if (!shell_is_capturing()) {
        shell_emit_raw_puts("\x1b[0m");
    }
}

static void append_int(char *dst, size_t cap, int value) {
    char rev[16];
    int pos = 0;
    int v = value;
    if (v < 0) {
        text_append(dst, cap, "-");
        v = -v;
    }
    if (v == 0) {
        rev[pos++] = '0';
    } else {
        while (v > 0 && pos < 15) {
            rev[pos++] = (char)('0' + (v % 10));
            v /= 10;
        }
    }
    for (int k = pos - 1; k >= 0; k--) {
        char one[2];
        one[0] = rev[k];
        one[1] = '\0';
        text_append(dst, cap, one);
    }
}

static int find_user_index(const char *name) {
    if (name == 0 || name[0] == '\0') {
        return -1;
    }
    char lower[AUTH_MAX_NAME];
    lower_copy(lower, sizeof(lower), name);
    for (int i = 0; i < user_count; i++) {
        if (user_table[i].active && text_equal(user_table[i].username, lower)) {
            return i;
        }
    }
    return -1;
}

static void normalize_perm_path(const char *path, char *out, size_t cap) {
    store_normalize_path(path, out, cap);
    if (out[0] == '\0') {
        text_copy(out, cap, "/");
    }
}

static auth_perm_entry_t *find_perm(const char *norm_path) {
    for (int i = 0; i < perm_count; i++) {
        if (text_equal(perm_table[i].path, norm_path)) {
            return &perm_table[i];
        }
    }
    return 0;
}

static auth_perm_entry_t *find_or_add_perm(const char *norm_path, int create) {
    auth_perm_entry_t *existing = find_perm(norm_path);
    if (existing != 0) {
        return existing;
    }
    if (!create || perm_count >= AUTH_MAX_PERMS) {
        return 0;
    }
    auth_perm_entry_t *entry = &perm_table[perm_count++];
    text_copy(entry->path, sizeof(entry->path), norm_path);
    text_copy(entry->owner, sizeof(entry->owner), "root");
    entry->allow_read = 1;
    entry->allow_write = 0;
    return entry;
}

static void save_users_db(void) {
    if (!vfs_is_mounted()) {
        return;
    }
    auth_begin_bypass();
    if (vfs_find_file("/etc", 0) != 0) {
        (void)vfs_mkdir("/etc");
    }
    users_buffer[0] = '\0';
    for (int i = 0; i < user_count; i++) {
        if (!user_table[i].active) {
            continue;
        }
        text_append(users_buffer, sizeof(users_buffer), user_table[i].username);
        text_append(users_buffer, sizeof(users_buffer), ":");
        append_int(users_buffer, sizeof(users_buffer), user_table[i].uid);
        text_append(users_buffer, sizeof(users_buffer), ":");
        text_append(users_buffer, sizeof(users_buffer), user_table[i].is_admin ? "admin" : "user");
        text_append(users_buffer, sizeof(users_buffer), "\n");
    }
    (void)persist_checked("/etc/users.db", users_buffer, append_checksum(users_buffer, sizeof(users_buffer), text_length(users_buffer)));
    auth_end_bypass();
}

static void save_perms_db(void) {
    if (!vfs_is_mounted()) {
        return;
    }
    auth_begin_bypass();
    if (vfs_find_file("/etc", 0) != 0) {
        (void)vfs_mkdir("/etc");
    }
    perms_buffer[0] = '\0';
    for (int i = 0; i < perm_count; i++) {
        text_append(perms_buffer, sizeof(perms_buffer), perm_table[i].path);
        text_append(perms_buffer, sizeof(perms_buffer), "|");
        text_append(perms_buffer, sizeof(perms_buffer), perm_table[i].owner);
        text_append(perms_buffer, sizeof(perms_buffer), "|");
        text_append(perms_buffer, sizeof(perms_buffer), perm_table[i].allow_read ? "r" : "-");
        text_append(perms_buffer, sizeof(perms_buffer), perm_table[i].allow_write ? "w" : "-");
        text_append(perms_buffer, sizeof(perms_buffer), "\n");
    }
    (void)persist_checked("/etc/perms.db", perms_buffer, append_checksum(perms_buffer, sizeof(perms_buffer), text_length(perms_buffer)));
    auth_end_bypass();
}

static void load_users_db(void) {
    if (!vfs_is_mounted()) {
        return;
    }
    size_t len = 0;
    if (vfs_read_file("/etc/users.db", users_buffer, sizeof(users_buffer) - 1U, &len) != 0 || len == 0) {
        return;
    }
    users_buffer[len] = '\0';
    if (!checksum_valid(users_buffer, len)) {
        return;
    }
    size_t i = 0;
    while (i < len) {
        char line[128];
        size_t lpos = 0;
        while (i < len && users_buffer[i] != '\n' && lpos + 1U < sizeof(line)) {
            line[lpos++] = users_buffer[i++];
        }
        if (i < len && users_buffer[i] == '\n') {
            i++;
        }
        line[lpos] = '\0';
        strip_cr(line);
        if (line[0] == '\0') {
            continue;
        }
        char *uid_text = 0;
        char *role_text = 0;
        int colons = 0;
        for (size_t k = 0; line[k] != '\0'; k++) {
            if (line[k] == ':') {
                colons++;
                if (uid_text == 0) {
                    line[k] = '\0';
                    uid_text = &line[k + 1U];
                } else if (role_text == 0) {
                    line[k] = '\0';
                    role_text = &line[k + 1U];
                }
            }
        }
        if (colons != 2 || line[0] == '\0' || !name_valid(line) || uid_text == 0 || role_text == 0) {
            continue;
        }
        strip_cr(role_text);
        if (!text_equal(role_text, "admin") && !text_equal(role_text, "user")) {
            continue;
        }
        char lower[AUTH_MAX_NAME];
        lower_copy(lower, sizeof(lower), line);
        int uid = 0;
        if (!uid_text_ok(uid_text, &uid)) {
            continue;
        }
        if (text_equal(lower, "root")) {
            if (uid != 0 || !text_equal(role_text, "admin")) {
                continue;
            }
        } else if (uid == 0) {
            continue;
        }
        int admin = text_equal(role_text, "admin") ? 1 : 0;
        int idx = find_user_index(lower);
        if (idx >= 0) {
            if (!text_equal(lower, "root") && !text_equal(lower, "user")) {
                user_table[idx].uid = uid;
                user_table[idx].is_admin = admin;
            }
            continue;
        }
        if (user_count < AUTH_MAX_USERS) {
            idx = user_count++;
            user_table[idx].active = 1;
            text_copy(user_table[idx].username, sizeof(user_table[idx].username), lower);
            user_table[idx].uid = uid;
            user_table[idx].is_admin = admin;
            if (uid >= next_uid) {
                next_uid = uid + 1;
            }
        }
    }
}

static void load_perms_db(void) {
    if (!vfs_is_mounted()) {
        return;
    }
    size_t len = 0;
    if (vfs_read_file("/etc/perms.db", perms_buffer, sizeof(perms_buffer) - 1U, &len) != 0 || len == 0) {
        return;
    }
    perms_buffer[len] = '\0';
    if (!checksum_valid(perms_buffer, len)) {
        return;
    }
    size_t i = 0;
    while (i < len) {
        char line[280];
        size_t lpos = 0;
        while (i < len && perms_buffer[i] != '\n' && lpos + 1U < sizeof(line)) {
            line[lpos++] = perms_buffer[i++];
        }
        if (i < len && perms_buffer[i] == '\n') {
            i++;
        }
        line[lpos] = '\0';
        strip_cr(line);
        if (line[0] == '\0') {
            continue;
        }
        char *owner = 0;
        char *mode = 0;
        int bars = 0;
        for (size_t k = 0; line[k] != '\0'; k++) {
            if (line[k] == '|') {
                bars++;
                if (owner == 0) {
                    line[k] = '\0';
                    owner = &line[k + 1U];
                } else if (mode == 0) {
                    line[k] = '\0';
                    mode = &line[k + 1U];
                }
            }
        }
        if (bars != 2 || line[0] == '\0' || owner == 0 || mode == 0) {
            continue;
        }
        strip_cr(owner);
        strip_cr(mode);
        if (!name_valid(owner) || mode[0] == '\0' || mode[1] == '\0' || mode[2] != '\0') {
            continue;
        }
        if ((mode[0] != 'r' && mode[0] != '-') || (mode[1] != 'w' && mode[1] != '-')) {
            continue;
        }
        if (line[0] != '/' && line[0] != '\\') {
            continue;
        }
        {
            char norm[AUTH_MAX_PATH];
            normalize_perm_path(line, norm, sizeof(norm));
            if (norm[0] != '/') {
                continue;
            }
            auth_perm_entry_t *entry = find_or_add_perm(norm, 1);
            if (entry != 0) {
                lower_copy(entry->owner, sizeof(entry->owner), owner);
                if (find_user_index(entry->owner) < 0 && !text_equal(entry->owner, "root")) {
                    entry->owner[0] = '\0';
                    text_copy(entry->owner, sizeof(entry->owner), "root");
                }
                entry->allow_read = mode[0] == 'r' ? 1 : 0;
                entry->allow_write = mode[1] == 'w' ? 1 : 0;
            }
        }
    }
}

static void ensure_builtin_users(void) {
    int root_idx = find_user_index("root");
    if (root_idx < 0 && user_count < AUTH_MAX_USERS) {
        root_idx = user_count++;
        user_table[root_idx].active = 1;
        text_copy(user_table[root_idx].username, sizeof(user_table[root_idx].username), "root");
    }
    if (root_idx >= 0) {
        user_table[root_idx].uid = 0;
        user_table[root_idx].is_admin = 1;
        user_table[root_idx].active = 1;
    }
    int user_idx = find_user_index("user");
    if (user_idx < 0 && user_count < AUTH_MAX_USERS) {
        user_idx = user_count++;
        user_table[user_idx].active = 1;
        text_copy(user_table[user_idx].username, sizeof(user_table[user_idx].username), "user");
    }
    if (user_idx >= 0) {
        user_table[user_idx].uid = 1000;
        user_table[user_idx].is_admin = 0;
        user_table[user_idx].active = 1;
    }
}

void auth_init(void) {
    spinlock_init(&auth_lock);
    spinlock_acquire(&auth_lock);
    user_count = 0;
    perm_count = 0;
    next_uid = 1001;
    bypass_depth = 0;
    auth_ready_flag = 0;

    text_copy(user_table[0].username, sizeof(user_table[0].username), "root");
    user_table[0].uid = 0;
    user_table[0].is_admin = 1;
    user_table[0].active = 1;

    text_copy(user_table[1].username, sizeof(user_table[1].username), "user");
    user_table[1].uid = 1000;
    user_table[1].is_admin = 0;
    user_table[1].active = 1;

    user_count = 2;
    current_index = 0;

    auth_ready_flag = 1;
    auth_begin_bypass();
    load_users_db();
    load_perms_db();
    ensure_builtin_users();
    int root_idx = find_user_index("root");
    current_index = root_idx >= 0 ? root_idx : 0;
    save_users_db();
    save_perms_db();
    auth_end_bypass();
    spinlock_release(&auth_lock);
}

const char *auth_current_user(void) {
    const char *name;
    spinlock_acquire(&auth_lock);
    if (current_index < 0 || current_index >= user_count || !user_table[current_index].active) {
        name = "root";
    } else {
        name = user_table[current_index].username;
    }
    spinlock_release(&auth_lock);
    return name;
}

int auth_current_uid(void) {
    int uid;
    spinlock_acquire(&auth_lock);
    if (current_index < 0 || current_index >= user_count) {
        uid = 0;
    } else {
        uid = user_table[current_index].uid;
    }
    spinlock_release(&auth_lock);
    return uid;
}

int auth_is_admin(void) {
    int admin;
    spinlock_acquire(&auth_lock);
    if (current_index < 0 || current_index >= user_count) {
        admin = 1;
    } else {
        admin = user_table[current_index].is_admin ? 1 : 0;
    }
    spinlock_release(&auth_lock);
    return admin;
}

int auth_is_ready(void) {
    int ready;
    spinlock_acquire(&auth_lock);
    ready = auth_ready_flag;
    spinlock_release(&auth_lock);
    return ready;
}

void auth_begin_bypass(void) {
    spinlock_acquire(&auth_lock);
    bypass_depth++;
    spinlock_release(&auth_lock);
}

void auth_end_bypass(void) {
    spinlock_acquire(&auth_lock);
    if (bypass_depth > 0) {
        bypass_depth--;
    }
    spinlock_release(&auth_lock);
}

int auth_bypass_active(void) {
    int active;
    spinlock_acquire(&auth_lock);
    active = bypass_depth > 0;
    spinlock_release(&auth_lock);
    return active;
}

int auth_switch_user(const char *username) {
    int idx;
    spinlock_acquire(&auth_lock);
    idx = find_user_index(username);
    if (idx < 0) {
        emit_amber("error ");
        emit_green("unknown user");
        emit_newline();
        spinlock_release(&auth_lock);
        return -1;
    }
    current_index = idx;
    emit_amber("user ");
    emit_green(user_table[current_index].username);
    emit_newline();
    spinlock_release(&auth_lock);
    return 0;
}

int auth_add_user(const char *username, int is_admin) {
    spinlock_acquire(&auth_lock);
    if (!auth_is_admin()) {
        emit_amber("denied ");
        emit_green("root required");
        emit_newline();
        spinlock_release(&auth_lock);
        return -1;
    }
    if (!name_valid(username) || user_count >= AUTH_MAX_USERS) {
        emit_amber("error ");
        emit_green("invalid user");
        emit_newline();
        spinlock_release(&auth_lock);
        return -1;
    }
    char lower[AUTH_MAX_NAME];
    lower_copy(lower, sizeof(lower), username);
    if (find_user_index(lower) >= 0) {
        emit_amber("exists ");
        emit_green(lower);
        emit_newline();
        spinlock_release(&auth_lock);
        return -1;
    }
    int slot = -1;
    for (int i = 0; i < user_count; i++) {
        if (!user_table[i].active) {
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        slot = user_count++;
    }
    text_copy(user_table[slot].username, sizeof(user_table[slot].username), lower);
    user_table[slot].uid = next_uid++;
    user_table[slot].is_admin = is_admin ? 1 : 0;
    user_table[slot].active = 1;
    save_users_db();
    emit_amber("added ");
    emit_green(lower);
    emit_amber(" uid ");
    emit_green_int(user_table[slot].uid);
    emit_newline();
    spinlock_release(&auth_lock);
    return 0;
}

int auth_remove_user(const char *username) {
    spinlock_acquire(&auth_lock);
    if (!auth_is_admin()) {
        emit_amber("denied ");
        emit_green("root required");
        emit_newline();
        spinlock_release(&auth_lock);
        return -1;
    }
    char lower[AUTH_MAX_NAME];
    lower_copy(lower, sizeof(lower), username == 0 ? "" : username);
    size_t n = text_length(lower);
    while (n > 0 && lower[n - 1U] == ' ') {
        lower[--n] = '\0';
    }
    int idx = find_user_index(lower);
    if (idx < 0) {
        emit_amber("not-found ");
        emit_green(lower);
        emit_newline();
        spinlock_release(&auth_lock);
        return -1;
    }
    if (text_equal(user_table[idx].username, "root") || idx == current_index) {
        emit_amber("rejected ");
        emit_green("cannot remove root or active user");
        emit_newline();
        spinlock_release(&auth_lock);
        return -1;
    }
    user_table[idx].active = 0;
    save_users_db();
    emit_amber("removed ");
    emit_green(user_table[idx].username);
    emit_newline();
    spinlock_release(&auth_lock);
    return 0;
}

int auth_set_owner(const char *path, const char *owner) {
    spinlock_acquire(&auth_lock);
    if (!auth_is_admin()) {
        emit_amber("denied ");
        emit_green("root required");
        emit_newline();
        spinlock_release(&auth_lock);
        return -1;
    }
    if (path == 0 || path[0] == '\0' || owner == 0 || owner[0] == '\0' || find_user_index(owner) < 0) {
        emit_amber("error ");
        emit_green("invalid owner");
        emit_newline();
        spinlock_release(&auth_lock);
        return -1;
    }
    char norm[AUTH_MAX_PATH];
    normalize_perm_path(path, norm, sizeof(norm));
    auth_perm_entry_t *entry = find_or_add_perm(norm, 1);
    if (entry == 0) {
        emit_amber("error ");
        emit_green("permission table full");
        emit_newline();
        spinlock_release(&auth_lock);
        return -1;
    }
    lower_copy(entry->owner, sizeof(entry->owner), owner);
    if (!entry->allow_read && !entry->allow_write) {
        entry->allow_read = 1;
    }
    save_perms_db();
    emit_amber("owner ");
    emit_green(norm);
    emit_amber(" user ");
    emit_green(entry->owner);
    emit_newline();
    spinlock_release(&auth_lock);
    return 0;
}

int auth_set_mode(const char *path, int allow_read, int allow_write) {
    spinlock_acquire(&auth_lock);
    if (path == 0 || path[0] == '\0') {
        emit_amber("error ");
        emit_green("invalid path");
        emit_newline();
        spinlock_release(&auth_lock);
        return -1;
    }
    char norm[AUTH_MAX_PATH];
    normalize_perm_path(path, norm, sizeof(norm));
    auth_perm_entry_t *entry = find_or_add_perm(norm, 1);
    if (entry == 0) {
        emit_amber("error ");
        emit_green("permission table full");
        emit_newline();
        spinlock_release(&auth_lock);
        return -1;
    }
    const char *cur = auth_current_user();
    if (!auth_is_admin() && !text_equal(entry->owner, cur)) {
        emit_amber("denied ");
        emit_green(norm);
        emit_newline();
        spinlock_release(&auth_lock);
        return -1;
    }
    if (!auth_is_admin() && (store_is_protected_path(norm) || database_path(norm) ||
        (norm[0] == '/' && norm[1] == 'a' && norm[2] == 'p' && norm[3] == 'p' && norm[4] == 's' && norm[5] == '/'))) {
        emit_amber("denied ");
        emit_green(norm);
        emit_newline();
        spinlock_release(&auth_lock);
        return -1;
    }
    entry->allow_read = allow_read ? 1 : 0;
    entry->allow_write = allow_write ? 1 : 0;
    save_perms_db();
    emit_amber("mode ");
    emit_green(norm);
    emit_amber(" perm ");
    if (entry->allow_read && entry->allow_write) {
        emit_green("rw");
    } else if (entry->allow_read) {
        emit_green("ro");
    } else if (entry->allow_write) {
        emit_green("wo");
    } else {
        emit_green("none");
    }
    emit_newline();
    spinlock_release(&auth_lock);
    return 0;
}

int auth_check_file_access(const char *actor, const char *path, int is_write) {
    int allowed;
    spinlock_acquire(&auth_lock);
    if (path == 0 || path[0] == '\0') {
        spinlock_release(&auth_lock);
        return 0;
    }
    char norm[AUTH_MAX_PATH];
    normalize_perm_path(path, norm, sizeof(norm));
    if (norm[0] != '/') {
        spinlock_release(&auth_lock);
        return 0;
    }

    const char *who = (actor != 0 && actor[0] != '\0') ? actor : auth_current_user();
    char lower[AUTH_MAX_NAME];
    lower_copy(lower, sizeof(lower), who);
    int uidx = find_user_index(lower);
    int is_adm = uidx >= 0 ? (user_table[uidx].is_admin ? 1 : 0) : 0;
    if (uidx < 0) {
        lower_copy(lower, sizeof(lower), auth_current_user());
        uidx = find_user_index(lower);
        is_adm = uidx >= 0 ? (user_table[uidx].is_admin ? 1 : 0) : auth_is_admin();
        if (uidx >= 0) {
            text_copy(lower, sizeof(lower), user_table[uidx].username);
        }
    }

    char actor_name[AUTH_MAX_NAME];
    char path_name[AUTH_MAX_PATH];
    int admin_flag = is_adm;
    int write_flag = is_write ? 1 : 0;
    text_copy(actor_name, sizeof(actor_name), lower);
    text_copy(path_name, sizeof(path_name), norm);
    spinlock_release(&auth_lock);

    int exists = vfs_is_mounted() && vfs_find_file(path_name, 0) == 0;
    int protected_path = store_is_protected_path(path_name);

    spinlock_acquire(&auth_lock);
    text_copy(lower, sizeof(lower), actor_name);
    text_copy(norm, sizeof(norm), path_name);
    is_adm = admin_flag;
    is_write = write_flag;

    if (database_path(norm) && !is_adm) {
        allowed = 0;
    } else if (!is_adm && text_starts(norm, "/apps/") && !text_equal(norm, "/apps/registry.db")) {
        auth_perm_entry_t *app_entry = find_perm(norm);
        if (app_entry != 0 && !text_equal(app_entry->owner, lower) && is_write) {
            allowed = 0;
        } else if (app_entry != 0 && !text_equal(app_entry->owner, lower) && !app_entry->allow_read) {
            allowed = 0;
        } else if (!exists) {
            allowed = is_write ? 0 : 1;
        } else if (app_entry == 0) {
            allowed = is_write ? 0 : 1;
        } else if (text_equal(app_entry->owner, lower)) {
            allowed = is_write ? app_entry->allow_write : app_entry->allow_read;
        } else {
            allowed = is_write ? 0 : app_entry->allow_read;
        }
    } else if (!exists) {
        if (!is_write) {
            allowed = 1;
        } else if (protected_path && !is_adm) {
            allowed = 0;
        } else {
            allowed = 1;
        }
    } else if (protected_path && is_write && !is_adm) {
        allowed = 0;
    } else if (is_adm) {
        allowed = 1;
    } else {
        auth_perm_entry_t *entry = find_perm(norm);
        if (entry == 0) {
            allowed = is_write ? 0 : 1;
        } else if (text_equal(entry->owner, lower)) {
            allowed = is_write ? entry->allow_write : entry->allow_read;
        } else {
            allowed = is_write ? 0 : entry->allow_read;
        }
    }
    spinlock_release(&auth_lock);
    return allowed;
}

int auth_guard_path(const char *path, int is_write) {
    int ready;
    int bypass;
    spinlock_acquire(&auth_lock);
    ready = auth_ready_flag;
    bypass = bypass_depth > 0;
    spinlock_release(&auth_lock);
    if (!ready || bypass) {
        return 0;
    }
    return auth_check_file_access(auth_current_user(), path, is_write) ? 0 : -1;
}

void auth_note_created(const char *path) {
    spinlock_acquire(&auth_lock);
    if (!auth_ready_flag || bypass_depth > 0 || path == 0 || path[0] == '\0') {
        spinlock_release(&auth_lock);
        return;
    }
    char norm[AUTH_MAX_PATH];
    normalize_perm_path(path, norm, sizeof(norm));
    auth_perm_entry_t *entry = find_or_add_perm(norm, 1);
    if (entry == 0) {
        spinlock_release(&auth_lock);
        return;
    }
    text_copy(entry->owner, sizeof(entry->owner), auth_current_user());
    entry->allow_read = 1;
    entry->allow_write = 1;
    save_perms_db();
    spinlock_release(&auth_lock);
}

void auth_note_removed(const char *path) {
    spinlock_acquire(&auth_lock);
    if (!auth_ready_flag || bypass_depth > 0 || path == 0 || path[0] == '\0') {
        spinlock_release(&auth_lock);
        return;
    }
    char norm[AUTH_MAX_PATH];
    normalize_perm_path(path, norm, sizeof(norm));
    size_t nlen = text_length(norm);
    int changed = 0;
    int i = 0;
    while (i < perm_count) {
        int match = text_equal(perm_table[i].path, norm);
        if (!match && nlen > 0 && text_starts(perm_table[i].path, norm) && perm_table[i].path[nlen] == '/') {
            match = 1;
        }
        if (match) {
            for (int k = i; k + 1 < perm_count; k++) {
                perm_table[k] = perm_table[k + 1];
            }
            perm_count--;
            changed = 1;
            continue;
        }
        i++;
    }
    if (changed) {
        save_perms_db();
    }
    spinlock_release(&auth_lock);
}

static void list_users(void) {
    for (int i = 0; i < user_count; i++) {
        if (!user_table[i].active) {
            continue;
        }
        emit_amber("user ");
        emit_green(user_table[i].username);
        emit_amber(" uid ");
        emit_green_int(user_table[i].uid);
        emit_amber(" role ");
        emit_green(user_table[i].is_admin ? "admin" : "user");
        emit_newline();
    }
}

static const char *skip_spaces(const char *s) {
    while (s != 0 && *s == ' ') {
        s++;
    }
    return s == 0 ? "" : s;
}

static void take_token(const char *src, char *out, size_t cap, const char **rest) {
    src = skip_spaces(src);
    size_t i = 0;
    while (src[i] != '\0' && src[i] != ' ' && i + 1U < cap) {
        out[i] = src[i];
        i++;
    }
    out[i] = '\0';
    while (src[i] != '\0' && src[i] != ' ') {
        i++;
    }
    *rest = skip_spaces(src + i);
}

int auth_execute_command(const char *line) {
    if (line == 0) {
        return -1;
    }
    line = skip_spaces(line);
    if (text_equal(line, "whoami")) {
        emit_amber("user ");
        emit_green(auth_current_user());
        emit_newline();
        return 0;
    }
    if (text_equal(line, "id")) {
        emit_amber("uid ");
        emit_green_int(auth_current_uid());
        emit_amber(" user ");
        emit_green(auth_current_user());
        emit_amber(" role ");
        emit_green(auth_is_admin() ? "admin" : "user");
        emit_newline();
        return 0;
    }
    if (text_equal(line, "su") || text_starts(line, "su ")) {
        const char *name = skip_spaces(line + 2);
        char user[AUTH_MAX_NAME];
        const char *rest = name;
        take_token(name, user, sizeof(user), &rest);
        if (user[0] == '\0') {
            emit_amber("usage ");
            emit_green("su <name>");
            emit_newline();
            return -1;
        }
        return auth_switch_user(user);
    }
    if (text_equal(line, "user") || text_equal(line, "user list")) {
        spinlock_acquire(&auth_lock);
        list_users();
        spinlock_release(&auth_lock);
        return 0;
    }
    if (text_starts(line, "user add ")) {
        char uname[AUTH_MAX_NAME];
        const char *rest = line + 9;
        take_token(rest, uname, sizeof(uname), &rest);
        char role[16];
        take_token(rest, role, sizeof(role), &rest);
        if (uname[0] == '\0') {
            emit_amber("usage ");
            emit_green("user add <name> [role]");
            emit_newline();
            return -1;
        }
        return auth_add_user(uname, text_equal(role, "admin") ? 1 : 0);
    }
    if (text_starts(line, "user del ")) {
        char uname[AUTH_MAX_NAME];
        const char *rest = line + 9;
        take_token(rest, uname, sizeof(uname), &rest);
        if (uname[0] == '\0') {
            emit_amber("usage ");
            emit_green("user del <name>");
            emit_newline();
            return -1;
        }
        return auth_remove_user(uname);
    }
    if (text_starts(line, "user ")) {
        emit_amber("usage ");
        emit_green("user list|add|del");
        emit_newline();
        return -1;
    }
    if (text_starts(line, "chown ")) {
        char owner[AUTH_MAX_NAME];
        const char *rest = line + 6;
        take_token(rest, owner, sizeof(owner), &rest);
        char path[AUTH_MAX_PATH];
        take_token(rest, path, sizeof(path), &rest);
        if (owner[0] == '\0' || path[0] == '\0') {
            emit_amber("usage ");
            emit_green("chown <user> <path>");
            emit_newline();
            return -1;
        }
        return auth_set_owner(path, owner);
    }
    if (text_starts(line, "chmod ")) {
        char mode[16];
        const char *rest = line + 6;
        take_token(rest, mode, sizeof(mode), &rest);
        char path[AUTH_MAX_PATH];
        take_token(rest, path, sizeof(path), &rest);
        for (size_t i = 0; mode[i] != '\0'; i++) {
            mode[i] = ascii_lower(mode[i]);
        }
        if (mode[0] == '\0' || path[0] == '\0') {
            emit_amber("usage ");
            emit_green("chmod <rw|ro|rwx|r-x|none> <path>");
            emit_newline();
            return -1;
        }
        int r = 1;
        int w = 0;
        if (text_equal(mode, "rw") || text_equal(mode, "rwx")) {
            r = 1;
            w = 1;
        } else if (text_equal(mode, "ro") || text_equal(mode, "r-x")) {
            r = 1;
            w = 0;
        } else if (text_equal(mode, "none")) {
            r = 0;
            w = 0;
        } else {
            emit_amber("usage ");
            emit_green("chmod <rw|ro|rwx|r-x|none> <path>");
            emit_newline();
            return -1;
        }
        return auth_set_mode(path, r, w);
    }
    return -1;
}
