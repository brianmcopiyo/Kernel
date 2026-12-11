#include "auth.h"
#include "auth/db.h"
#include "shell.h"
#include "store.h"
#include "../fs/vfs.h"

spinlock_t auth_lock;
auth_user_t user_table[AUTH_MAX_USERS];
int user_count = 0;
int current_index = 0;
int next_uid = 1001;
auth_perm_entry_t perm_table[AUTH_MAX_PERMS];
int perm_count = 0;
int auth_ready_flag = 0;
int bypass_depth = 0;
char users_buffer[1024];
char perms_buffer[4096];

size_t auth_text_length(const char *s) {
    size_t n = 0;
    while (s != 0 && s[n] != '\0') {
        n++;
    }
    return n;
}

int auth_text_equal(const char *a, const char *b) {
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

int auth_text_starts(const char *s, const char *prefix) {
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

void auth_text_copy(char *dst, size_t cap, const char *src) {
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

void auth_text_append(char *dst, size_t cap, const char *src) {
    size_t cur = auth_text_length(dst);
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

char auth_ascii_lower(char c) {
    if (c >= 'A' && c <= 'Z') {
        return (char)(c + ('a' - 'A'));
    }
    return c;
}

int auth_database_path(const char *norm) {
    return auth_text_equal(norm, "/etc/users.db") ||
           auth_text_equal(norm, "/etc/perms.db") ||
           auth_text_equal(norm, "/apps/registry.db") ||
           auth_text_equal(norm, "/packages.db") ||
           auth_text_equal(norm, "/store/system.next") ||
           auth_text_equal(norm, "/store/staging/kernel.elf") ||
           auth_text_equal(norm, "/boot/kernel.elf");
}

void auth_lower_copy(char *dst, size_t cap, const char *src) {
    size_t i = 0;
    if (dst == 0 || cap == 0) {
        return;
    }
    if (src != 0) {
        while (i + 1U < cap && src[i] != '\0') {
            dst[i] = auth_ascii_lower(src[i]);
            i++;
        }
    }
    dst[i] = '\0';
}

int auth_name_valid(const char *name) {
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

void auth_emit_amber(const char *s) {
    if (!shell_is_capturing()) {
        shell_emit_raw_puts("\x1b[38;2;210;153;34m");
    }
    shell_emit_raw_puts(s);
}

void auth_emit_green(const char *s) {
    if (!shell_is_capturing()) {
        shell_emit_raw_puts("\x1b[38;2;126;231;135m");
    }
    shell_emit_raw_puts(s);
}

void auth_emit_green_int(int v) {
    if (!shell_is_capturing()) {
        shell_emit_raw_puts("\x1b[38;2;126;231;135m");
    }
    if (v < 0) {
        shell_emit_raw_putc('-');
        v = -v;
    }
    shell_emit_raw_put_dec((unsigned long long)v);
}

void auth_emit_newline(void) {
    shell_emit_raw_putc('\n');
    if (!shell_is_capturing()) {
        shell_emit_raw_puts("\x1b[0m");
    }
}

int auth_find_user_index(const char *name) {
    if (name == 0 || name[0] == '\0') {
        return -1;
    }
    char lower[AUTH_MAX_NAME];
    auth_lower_copy(lower, sizeof(lower), name);
    for (int i = 0; i < user_count; i++) {
        if (user_table[i].active && auth_text_equal(user_table[i].username, lower)) {
            return i;
        }
    }
    return -1;
}

void auth_normalize_perm_path(const char *path, char *out, size_t cap) {
    store_normalize_path(path, out, cap);
    if (out[0] == '\0') {
        auth_text_copy(out, cap, "/");
    }
}

auth_perm_entry_t *auth_find_perm(const char *norm_path) {
    for (int i = 0; i < perm_count; i++) {
        if (auth_text_equal(perm_table[i].path, norm_path)) {
            return &perm_table[i];
        }
    }
    return 0;
}

auth_perm_entry_t *auth_find_or_add_perm(const char *norm_path, int create) {
    auth_perm_entry_t *existing = auth_find_perm(norm_path);
    if (existing != 0) {
        return existing;
    }
    if (!create || perm_count >= AUTH_MAX_PERMS) {
        return 0;
    }
    auth_perm_entry_t *entry = &perm_table[perm_count++];
    auth_text_copy(entry->path, sizeof(entry->path), norm_path);
    auth_text_copy(entry->owner, sizeof(entry->owner), "root");
    entry->allow_read = 1;
    entry->allow_write = 0;
    return entry;
}

void auth_init(void) {
    spinlock_init(&auth_lock);
    spinlock_acquire(&auth_lock);
    user_count = 0;
    perm_count = 0;
    next_uid = 1001;
    bypass_depth = 0;
    auth_ready_flag = 0;

    auth_text_copy(user_table[0].username, sizeof(user_table[0].username), "root");
    user_table[0].uid = 0;
    user_table[0].is_admin = 1;
    user_table[0].active = 1;

    auth_text_copy(user_table[1].username, sizeof(user_table[1].username), "user");
    user_table[1].uid = 1000;
    user_table[1].is_admin = 0;
    user_table[1].active = 1;

    user_count = 2;
    current_index = 0;

    auth_ready_flag = 1;
    auth_begin_bypass();
    auth_load_users_db();
    auth_load_perms_db();
    auth_ensure_builtin_users();
    int root_idx = auth_find_user_index("root");
    current_index = root_idx >= 0 ? root_idx : 0;
    auth_save_users_db();
    auth_save_perms_db();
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
    idx = auth_find_user_index(username);
    if (idx < 0) {
        auth_emit_amber("error ");
        auth_emit_green("unknown user");
        auth_emit_newline();
        spinlock_release(&auth_lock);
        return -1;
    }
    current_index = idx;
    auth_emit_amber("user ");
    auth_emit_green(user_table[current_index].username);
    auth_emit_newline();
    spinlock_release(&auth_lock);
    return 0;
}

int auth_add_user(const char *username, int is_admin) {
    spinlock_acquire(&auth_lock);
    if (!auth_is_admin()) {
        auth_emit_amber("denied ");
        auth_emit_green("root required");
        auth_emit_newline();
        spinlock_release(&auth_lock);
        return -1;
    }
    if (!auth_name_valid(username) || user_count >= AUTH_MAX_USERS) {
        auth_emit_amber("error ");
        auth_emit_green("invalid user");
        auth_emit_newline();
        spinlock_release(&auth_lock);
        return -1;
    }
    char lower[AUTH_MAX_NAME];
    auth_lower_copy(lower, sizeof(lower), username);
    if (auth_find_user_index(lower) >= 0) {
        auth_emit_amber("exists ");
        auth_emit_green(lower);
        auth_emit_newline();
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
    auth_text_copy(user_table[slot].username, sizeof(user_table[slot].username), lower);
    user_table[slot].uid = next_uid++;
    user_table[slot].is_admin = is_admin ? 1 : 0;
    user_table[slot].active = 1;
    auth_save_users_db();
    auth_emit_amber("added ");
    auth_emit_green(lower);
    auth_emit_amber(" uid ");
    auth_emit_green_int(user_table[slot].uid);
    auth_emit_newline();
    spinlock_release(&auth_lock);
    return 0;
}

int auth_remove_user(const char *username) {
    spinlock_acquire(&auth_lock);
    if (!auth_is_admin()) {
        auth_emit_amber("denied ");
        auth_emit_green("root required");
        auth_emit_newline();
        spinlock_release(&auth_lock);
        return -1;
    }
    char lower[AUTH_MAX_NAME];
    auth_lower_copy(lower, sizeof(lower), username == 0 ? "" : username);
    size_t n = auth_text_length(lower);
    while (n > 0 && lower[n - 1U] == ' ') {
        lower[--n] = '\0';
    }
    int idx = auth_find_user_index(lower);
    if (idx < 0) {
        auth_emit_amber("not-found ");
        auth_emit_green(lower);
        auth_emit_newline();
        spinlock_release(&auth_lock);
        return -1;
    }
    if (auth_text_equal(user_table[idx].username, "root") || idx == current_index) {
        auth_emit_amber("rejected ");
        auth_emit_green("cannot remove root or active user");
        auth_emit_newline();
        spinlock_release(&auth_lock);
        return -1;
    }
    user_table[idx].active = 0;
    auth_save_users_db();
    auth_emit_amber("removed ");
    auth_emit_green(user_table[idx].username);
    auth_emit_newline();
    spinlock_release(&auth_lock);
    return 0;
}

int auth_set_owner(const char *path, const char *owner) {
    spinlock_acquire(&auth_lock);
    if (!auth_is_admin()) {
        auth_emit_amber("denied ");
        auth_emit_green("root required");
        auth_emit_newline();
        spinlock_release(&auth_lock);
        return -1;
    }
    if (path == 0 || path[0] == '\0' || owner == 0 || owner[0] == '\0' || auth_find_user_index(owner) < 0) {
        auth_emit_amber("error ");
        auth_emit_green("invalid owner");
        auth_emit_newline();
        spinlock_release(&auth_lock);
        return -1;
    }
    char norm[AUTH_MAX_PATH];
    auth_normalize_perm_path(path, norm, sizeof(norm));
    auth_perm_entry_t *entry = auth_find_or_add_perm(norm, 1);
    if (entry == 0) {
        auth_emit_amber("error ");
        auth_emit_green("permission table full");
        auth_emit_newline();
        spinlock_release(&auth_lock);
        return -1;
    }
    auth_lower_copy(entry->owner, sizeof(entry->owner), owner);
    if (!entry->allow_read && !entry->allow_write) {
        entry->allow_read = 1;
    }
    auth_save_perms_db();
    auth_emit_amber("owner ");
    auth_emit_green(norm);
    auth_emit_amber(" user ");
    auth_emit_green(entry->owner);
    auth_emit_newline();
    spinlock_release(&auth_lock);
    return 0;
}

int auth_set_mode(const char *path, int allow_read, int allow_write) {
    spinlock_acquire(&auth_lock);
    if (path == 0 || path[0] == '\0') {
        auth_emit_amber("error ");
        auth_emit_green("invalid path");
        auth_emit_newline();
        spinlock_release(&auth_lock);
        return -1;
    }
    char norm[AUTH_MAX_PATH];
    auth_normalize_perm_path(path, norm, sizeof(norm));
    auth_perm_entry_t *entry = auth_find_or_add_perm(norm, 1);
    if (entry == 0) {
        auth_emit_amber("error ");
        auth_emit_green("permission table full");
        auth_emit_newline();
        spinlock_release(&auth_lock);
        return -1;
    }
    const char *cur = auth_current_user();
    if (!auth_is_admin() && !auth_text_equal(entry->owner, cur)) {
        auth_emit_amber("denied ");
        auth_emit_green(norm);
        auth_emit_newline();
        spinlock_release(&auth_lock);
        return -1;
    }
    if (!auth_is_admin() && (store_is_protected_path(norm) || auth_database_path(norm) ||
        (norm[0] == '/' && norm[1] == 'a' && norm[2] == 'p' && norm[3] == 'p' && norm[4] == 's' && norm[5] == '/'))) {
        auth_emit_amber("denied ");
        auth_emit_green(norm);
        auth_emit_newline();
        spinlock_release(&auth_lock);
        return -1;
    }
    entry->allow_read = allow_read ? 1 : 0;
    entry->allow_write = allow_write ? 1 : 0;
    auth_save_perms_db();
    auth_emit_amber("mode ");
    auth_emit_green(norm);
    auth_emit_amber(" perm ");
    if (entry->allow_read && entry->allow_write) {
        auth_emit_green("rw");
    } else if (entry->allow_read) {
        auth_emit_green("ro");
    } else if (entry->allow_write) {
        auth_emit_green("wo");
    } else {
        auth_emit_green("none");
    }
    auth_emit_newline();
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
    auth_normalize_perm_path(path, norm, sizeof(norm));
    if (norm[0] != '/') {
        spinlock_release(&auth_lock);
        return 0;
    }

    const char *who = (actor != 0 && actor[0] != '\0') ? actor : auth_current_user();
    char lower[AUTH_MAX_NAME];
    auth_lower_copy(lower, sizeof(lower), who);
    int uidx = auth_find_user_index(lower);
    int is_adm = uidx >= 0 ? (user_table[uidx].is_admin ? 1 : 0) : 0;
    if (uidx < 0) {
        auth_lower_copy(lower, sizeof(lower), auth_current_user());
        uidx = auth_find_user_index(lower);
        is_adm = uidx >= 0 ? (user_table[uidx].is_admin ? 1 : 0) : auth_is_admin();
        if (uidx >= 0) {
            auth_text_copy(lower, sizeof(lower), user_table[uidx].username);
        }
    }

    char actor_name[AUTH_MAX_NAME];
    char path_name[AUTH_MAX_PATH];
    int admin_flag = is_adm;
    int write_flag = is_write ? 1 : 0;
    auth_text_copy(actor_name, sizeof(actor_name), lower);
    auth_text_copy(path_name, sizeof(path_name), norm);
    spinlock_release(&auth_lock);

    int exists = vfs_is_mounted() && vfs_find_file(path_name, 0) == 0;
    int protected_path = store_is_protected_path(path_name);

    spinlock_acquire(&auth_lock);
    auth_text_copy(lower, sizeof(lower), actor_name);
    auth_text_copy(norm, sizeof(norm), path_name);
    is_adm = admin_flag;
    is_write = write_flag;

    if (auth_database_path(norm) && !is_adm) {
        allowed = 0;
    } else if (!is_adm && auth_text_starts(norm, "/apps/") && !auth_text_equal(norm, "/apps/registry.db")) {
        auth_perm_entry_t *app_entry = auth_find_perm(norm);
        if (app_entry != 0 && !auth_text_equal(app_entry->owner, lower) && is_write) {
            allowed = 0;
        } else if (app_entry != 0 && !auth_text_equal(app_entry->owner, lower) && !app_entry->allow_read) {
            allowed = 0;
        } else if (!exists) {
            allowed = is_write ? 0 : 1;
        } else if (app_entry == 0) {
            allowed = is_write ? 0 : 1;
        } else if (auth_text_equal(app_entry->owner, lower)) {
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
        auth_perm_entry_t *entry = auth_find_perm(norm);
        if (entry == 0) {
            allowed = is_write ? 0 : 1;
        } else if (auth_text_equal(entry->owner, lower)) {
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
    auth_normalize_perm_path(path, norm, sizeof(norm));
    auth_perm_entry_t *entry = auth_find_or_add_perm(norm, 1);
    if (entry == 0) {
        spinlock_release(&auth_lock);
        return;
    }
    auth_text_copy(entry->owner, sizeof(entry->owner), auth_current_user());
    entry->allow_read = 1;
    entry->allow_write = 1;
    auth_save_perms_db();
    spinlock_release(&auth_lock);
}

void auth_note_removed(const char *path) {
    spinlock_acquire(&auth_lock);
    if (!auth_ready_flag || bypass_depth > 0 || path == 0 || path[0] == '\0') {
        spinlock_release(&auth_lock);
        return;
    }
    char norm[AUTH_MAX_PATH];
    auth_normalize_perm_path(path, norm, sizeof(norm));
    size_t nlen = auth_text_length(norm);
    int changed = 0;
    int i = 0;
    while (i < perm_count) {
        int match = auth_text_equal(perm_table[i].path, norm);
        if (!match && nlen > 0 && auth_text_starts(perm_table[i].path, norm) && perm_table[i].path[nlen] == '/') {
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
        auth_save_perms_db();
    }
    spinlock_release(&auth_lock);
}

int auth_execute_command(const char *line) {
    return auth_command_execute(line);
}
