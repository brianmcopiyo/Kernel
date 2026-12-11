#include "db.h"
#include <stdint.h>
#include "../../fs/vfs.h"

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
    n = auth_text_length(s);
    while (n > 0 && (s[n - 1U] == '\r' || s[n - 1U] == ' ')) {
        s[--n] = '\0';
    }
}

static int persist_checked(const char *path, const char *data, size_t len) {
    char check[4096];
    char previous[4096];
    size_t got = 0;
    size_t previous_len = 0;
    size_t i;
    int attempt;
    int had_previous = 0;
    if (path == 0 || data == 0 || len >= sizeof(check)) {
        return -1;
    }
    if (vfs_read_file(path, previous, sizeof(previous), &previous_len) == 0 && previous_len > 0 && previous_len < sizeof(previous)) {
        had_previous = 1;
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
    if (had_previous) {
        (void)vfs_write_file(path, previous, previous_len);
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

static void append_int(char *dst, size_t cap, int value) {
    char rev[16];
    int pos = 0;
    int v = value;
    if (v < 0) {
        auth_text_append(dst, cap, "-");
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
        auth_text_append(dst, cap, one);
    }
}

void auth_save_users_db(void) {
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
        auth_text_append(users_buffer, sizeof(users_buffer), user_table[i].username);
        auth_text_append(users_buffer, sizeof(users_buffer), ":");
        append_int(users_buffer, sizeof(users_buffer), user_table[i].uid);
        auth_text_append(users_buffer, sizeof(users_buffer), ":");
        auth_text_append(users_buffer, sizeof(users_buffer), user_table[i].is_admin ? "admin" : "user");
        auth_text_append(users_buffer, sizeof(users_buffer), "\n");
    }
    (void)persist_checked("/etc/users.db", users_buffer, append_checksum(users_buffer, sizeof(users_buffer), auth_text_length(users_buffer)));
    auth_end_bypass();
}

void auth_save_perms_db(void) {
    if (!vfs_is_mounted()) {
        return;
    }
    auth_begin_bypass();
    if (vfs_find_file("/etc", 0) != 0) {
        (void)vfs_mkdir("/etc");
    }
    perms_buffer[0] = '\0';
    for (int i = 0; i < perm_count; i++) {
        auth_text_append(perms_buffer, sizeof(perms_buffer), perm_table[i].path);
        auth_text_append(perms_buffer, sizeof(perms_buffer), "|");
        auth_text_append(perms_buffer, sizeof(perms_buffer), perm_table[i].owner);
        auth_text_append(perms_buffer, sizeof(perms_buffer), "|");
        auth_text_append(perms_buffer, sizeof(perms_buffer), perm_table[i].allow_read ? "r" : "-");
        auth_text_append(perms_buffer, sizeof(perms_buffer), perm_table[i].allow_write ? "w" : "-");
        auth_text_append(perms_buffer, sizeof(perms_buffer), "\n");
    }
    (void)persist_checked("/etc/perms.db", perms_buffer, append_checksum(perms_buffer, sizeof(perms_buffer), auth_text_length(perms_buffer)));
    auth_end_bypass();
}

void auth_load_users_db(void) {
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
        if (colons != 2 || line[0] == '\0' || !auth_name_valid(line) || uid_text == 0 || role_text == 0) {
            continue;
        }
        strip_cr(role_text);
        if (!auth_text_equal(role_text, "admin") && !auth_text_equal(role_text, "user")) {
            continue;
        }
        char lower[AUTH_MAX_NAME];
        auth_lower_copy(lower, sizeof(lower), line);
        int uid = 0;
        if (!uid_text_ok(uid_text, &uid)) {
            continue;
        }
        if (auth_text_equal(lower, "root")) {
            if (uid != 0 || !auth_text_equal(role_text, "admin")) {
                continue;
            }
        } else if (uid == 0) {
            continue;
        }
        int admin = auth_text_equal(role_text, "admin") ? 1 : 0;
        int idx = auth_find_user_index(lower);
        if (idx >= 0) {
            if (!auth_text_equal(lower, "root") && !auth_text_equal(lower, "user")) {
                user_table[idx].uid = uid;
                user_table[idx].is_admin = admin;
            }
            continue;
        }
        if (user_count < AUTH_MAX_USERS) {
            idx = user_count++;
            user_table[idx].active = 1;
            auth_text_copy(user_table[idx].username, sizeof(user_table[idx].username), lower);
            user_table[idx].uid = uid;
            user_table[idx].is_admin = admin;
            if (uid >= next_uid) {
                next_uid = uid + 1;
            }
        }
    }
}

void auth_load_perms_db(void) {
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
        if (!auth_name_valid(owner) || mode[0] == '\0' || mode[1] == '\0' || mode[2] != '\0') {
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
            auth_normalize_perm_path(line, norm, sizeof(norm));
            if (norm[0] != '/') {
                continue;
            }
            auth_perm_entry_t *entry = auth_find_or_add_perm(norm, 1);
            if (entry != 0) {
                auth_lower_copy(entry->owner, sizeof(entry->owner), owner);
                if (auth_find_user_index(entry->owner) < 0 && !auth_text_equal(entry->owner, "root")) {
                    entry->owner[0] = '\0';
                    auth_text_copy(entry->owner, sizeof(entry->owner), "root");
                }
                entry->allow_read = mode[0] == 'r' ? 1 : 0;
                entry->allow_write = mode[1] == 'w' ? 1 : 0;
            }
        }
    }
}

void auth_ensure_builtin_users(void) {
    int root_idx = auth_find_user_index("root");
    if (root_idx < 0 && user_count < AUTH_MAX_USERS) {
        root_idx = user_count++;
        user_table[root_idx].active = 1;
        auth_text_copy(user_table[root_idx].username, sizeof(user_table[root_idx].username), "root");
    }
    if (root_idx >= 0) {
        user_table[root_idx].uid = 0;
        user_table[root_idx].is_admin = 1;
        user_table[root_idx].active = 1;
    }
    int user_idx = auth_find_user_index("user");
    if (user_idx < 0 && user_count < AUTH_MAX_USERS) {
        user_idx = user_count++;
        user_table[user_idx].active = 1;
        auth_text_copy(user_table[user_idx].username, sizeof(user_table[user_idx].username), "user");
    }
    if (user_idx >= 0) {
        user_table[user_idx].uid = 1000;
        user_table[user_idx].is_admin = 0;
        user_table[user_idx].active = 1;
    }
}
