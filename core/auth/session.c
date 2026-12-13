#include "db.h"
#include "../shell.h"
#include "../store.h"
#include "../../fs/vfs.h"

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
