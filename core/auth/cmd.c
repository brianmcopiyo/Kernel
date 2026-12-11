#include "db.h"

static void list_users(void) {
    for (int i = 0; i < user_count; i++) {
        if (!user_table[i].active) {
            continue;
        }
        auth_emit_amber("user ");
        auth_emit_green(user_table[i].username);
        auth_emit_amber(" uid ");
        auth_emit_green_int(user_table[i].uid);
        auth_emit_amber(" role ");
        auth_emit_green(user_table[i].is_admin ? "admin" : "user");
        auth_emit_newline();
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

int auth_command_execute(const char *line) {
    if (line == 0) {
        return -1;
    }
    line = skip_spaces(line);
    if (auth_text_equal(line, "whoami")) {
        auth_emit_amber("user ");
        auth_emit_green(auth_current_user());
        auth_emit_newline();
        return 0;
    }
    if (auth_text_equal(line, "id")) {
        auth_emit_amber("uid ");
        auth_emit_green_int(auth_current_uid());
        auth_emit_amber(" user ");
        auth_emit_green(auth_current_user());
        auth_emit_amber(" role ");
        auth_emit_green(auth_is_admin() ? "admin" : "user");
        auth_emit_newline();
        return 0;
    }
    if (auth_text_equal(line, "su") || auth_text_starts(line, "su ")) {
        const char *name = skip_spaces(line + 2);
        char user[AUTH_MAX_NAME];
        const char *rest = name;
        take_token(name, user, sizeof(user), &rest);
        if (user[0] == '\0') {
            auth_emit_amber("usage ");
            auth_emit_green("su <name>");
            auth_emit_newline();
            return -1;
        }
        return auth_switch_user(user);
    }
    if (auth_text_equal(line, "user") || auth_text_equal(line, "user list")) {
        spinlock_acquire(&auth_lock);
        list_users();
        spinlock_release(&auth_lock);
        return 0;
    }
    if (auth_text_starts(line, "user add ")) {
        char uname[AUTH_MAX_NAME];
        const char *rest = line + 9;
        take_token(rest, uname, sizeof(uname), &rest);
        char role[16];
        take_token(rest, role, sizeof(role), &rest);
        if (uname[0] == '\0') {
            auth_emit_amber("usage ");
            auth_emit_green("user add <name> [role]");
            auth_emit_newline();
            return -1;
        }
        return auth_add_user(uname, auth_text_equal(role, "admin") ? 1 : 0);
    }
    if (auth_text_starts(line, "user del ")) {
        char uname[AUTH_MAX_NAME];
        const char *rest = line + 9;
        take_token(rest, uname, sizeof(uname), &rest);
        if (uname[0] == '\0') {
            auth_emit_amber("usage ");
            auth_emit_green("user del <name>");
            auth_emit_newline();
            return -1;
        }
        return auth_remove_user(uname);
    }
    if (auth_text_starts(line, "user ")) {
        auth_emit_amber("usage ");
        auth_emit_green("user list|add|del");
        auth_emit_newline();
        return -1;
    }
    if (auth_text_starts(line, "chown ")) {
        char owner[AUTH_MAX_NAME];
        const char *rest = line + 6;
        take_token(rest, owner, sizeof(owner), &rest);
        char path[AUTH_MAX_PATH];
        take_token(rest, path, sizeof(path), &rest);
        if (owner[0] == '\0' || path[0] == '\0') {
            auth_emit_amber("usage ");
            auth_emit_green("chown <user> <path>");
            auth_emit_newline();
            return -1;
        }
        return auth_set_owner(path, owner);
    }
    if (auth_text_starts(line, "chmod ")) {
        char mode[16];
        const char *rest = line + 6;
        take_token(rest, mode, sizeof(mode), &rest);
        char path[AUTH_MAX_PATH];
        take_token(rest, path, sizeof(path), &rest);
        for (size_t i = 0; mode[i] != '\0'; i++) {
            mode[i] = auth_ascii_lower(mode[i]);
        }
        if (mode[0] == '\0' || path[0] == '\0') {
            auth_emit_amber("usage ");
            auth_emit_green("chmod <rw|ro|rwx|r-x|none> <path>");
            auth_emit_newline();
            return -1;
        }
        int r = 1;
        int w = 0;
        if (auth_text_equal(mode, "rw") || auth_text_equal(mode, "rwx")) {
            r = 1;
            w = 1;
        } else if (auth_text_equal(mode, "ro") || auth_text_equal(mode, "r-x")) {
            r = 1;
            w = 0;
        } else if (auth_text_equal(mode, "none")) {
            r = 0;
            w = 0;
        } else {
            auth_emit_amber("usage ");
            auth_emit_green("chmod <rw|ro|rwx|r-x|none> <path>");
            auth_emit_newline();
            return -1;
        }
        return auth_set_mode(path, r, w);
    }
    return -1;
}
