#include "db.h"
#include "../shell.h"
#include "../store.h"
#include "../../fs/vfs.h"

int auth_set_owner(const char *path, const char *owner) {
    spinlock_acquire(&auth_lock);
    if (!auth_is_admin()) {
        auth_emit_amber("denied ");
        auth_emit_green("root required");
        auth_emit_newline();
        spinlock_release(&auth_lock);
        return -1;
    }
    if (path == 0 || path[0] == '\0' || path[0] == '.' || owner == 0 || owner[0] == '\0' ||
        auth_find_user_index(owner) < 0) {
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
        spinlock_release(&auth_lock);
        return 0;
    }
    if (!user_table[uidx].active) {
        spinlock_release(&auth_lock);
        return 0;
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

