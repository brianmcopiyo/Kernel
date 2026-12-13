#include "internal.h"
#include "../shell.h"
#include "../../net/net.h"
#include "../../drivers/console/console.h"
#include "../auth.h"

int store_set_unsigned_allowed(int allowed) {
    spinlock_acquire(&store_lock);
    if (!auth_is_admin()) {
        set_error("Administrator privilege required.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    unsigned_allowed = allowed ? 1 : 0;
    do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
}

int store_unsigned_allowed(void) {
    spinlock_acquire(&store_lock);
    do { __typeof__(unsigned_allowed) lock_rc = (unsigned_allowed); spinlock_release(&store_lock); return lock_rc; } while (0);
}

int store_set_unsigned_restrict(int enforced) {
    spinlock_acquire(&store_lock);
    if (!auth_is_admin()) {
        set_error("Administrator privilege required.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    vfs_set_unsigned_restrict(enforced);
    do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
}

int store_unsigned_restrict(void) {
    spinlock_acquire(&store_lock);
    do { __typeof__(vfs_unsigned_restrict()) lock_rc = (vfs_unsigned_restrict()); spinlock_release(&store_lock); return lock_rc; } while (0);
}

int store_set_signed_protect(int allowed) {
    spinlock_acquire(&store_lock);
    if (!auth_is_admin()) {
        set_error("Administrator privilege required.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    vfs_set_signed_protect(allowed);
    do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
}

int store_signed_protect(void) {
    spinlock_acquire(&store_lock);
    do { __typeof__(vfs_signed_protect()) lock_rc = (vfs_signed_protect()); spinlock_release(&store_lock); return lock_rc; } while (0);
}

const char *next_word(const char *p, char *out, size_t cap) {
    while (*p == ' ') {
        p++;
    }
    size_t n = 0;
    while (*p != '\0' && *p != ' ') {
        if (n + 1U < cap) {
            out[n++] = *p;
        }
        p++;
    }
    out[n] = '\0';
    return p;
}

void load_allow(const char *name, char *out, size_t cap) {
    out[0] = '\0';
    char path[40];
    sidecar_path(name, ".acl", path, sizeof(path));
    size_t len = 0;
    if (vfs_read_file(path, out, cap - 1U, &len) != 0) {
        out[0] = '\0';
        return;
    }
    out[len] = '\0';
}

int begin_app(const char *name) {
    if (load_registry() != 0) {
        return -1;
    }
    if (!name_ok(name)) {
        set_error("Invalid package name.");
        return -1;
    }
    int idx = find_installed(name);
    if (idx < 0) {
        set_error("Package not installed.");
        return -1;
    }
    char allow[96];
    load_allow(name, allow, sizeof(allow));
    vfs_set_app_policy(installed_table[idx].signed_package, allow);
    vfs_set_restricted(1);
    return 0;
}

void end_app(void) {
    vfs_set_restricted(0);
    vfs_set_app_policy(0, "");
}

int deny_if_blocked(const char *path, int op) {
    if (!auth_check_file_access(auth_current_user(), path, op == VFS_OP_WRITE)) {
        set_error("Permission denied.");
        return -1;
    }
    if (!vfs_path_allowed(path, op)) {
        set_error("Protected path rejected.");
        return -1;
    }
    return 0;
}

void append_out(char *out, size_t cap, size_t *pos, const char *text) {
    if (out == 0 || cap == 0 || pos == 0 || text == 0) {
        return;
    }
    size_t i = 0;
    while (text[i] != '\0' && *pos + 1U < cap) {
        out[(*pos)++] = text[i++];
    }
    out[*pos] = '\0';
}

void append_out_uint(char *out, size_t cap, size_t *pos, unsigned int value) {
    char digits[12];
    size_t n = 0;
    if (value == 0) {
        append_out(out, cap, pos, "0");
        return;
    }
    while (value > 0 && n < sizeof(digits)) {
        digits[n++] = (char)('0' + (value % 10U));
        value /= 10U;
    }
    while (n > 0) {
        char one[2];
        one[0] = digits[--n];
        one[1] = '\0';
        append_out(out, cap, pos, one);
    }
}

int store_app_command(const char *args, char *out, size_t cap, size_t *out_len) {
    spinlock_acquire(&store_lock);
    last_error[0] = '\0';
    if (out_len != 0) {
        *out_len = 0;
    }
    char app[STORE_NAME_MAX];
    char op[16];
    char first[VFS_PATH_MAX];
    char second[VFS_PATH_MAX];
    const char *rest = next_word(args == 0 ? "" : args, app, sizeof(app));
    rest = next_word(rest, op, sizeof(op));
    rest = next_word(rest, first, sizeof(first));
    if (app[0] == '\0' || op[0] == '\0' || first[0] == '\0') {
        set_error("Usage: store exec <app> <read|write|append|stat|rm> <path>");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (begin_app(app) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    int rc = -1;
    if (text_equal(op, "read")) {
        if (deny_if_blocked(first, VFS_OP_READ) == 0) {
            size_t len = 0;
            if (out != 0 && cap > 0 && vfs_read_file(first, out, cap - 1U, &len) == 0) {
                out[len] = '\0';
                if (out_len != 0) {
                    *out_len = len;
                }
                rc = 0;
            } else {
                set_error("App file operation failed.");
            }
        }
    } else if (text_equal(op, "write") || text_equal(op, "append")) {
        while (*rest == ' ') {
            rest++;
        }
        if (deny_if_blocked(first, VFS_OP_WRITE) == 0) {
            size_t len = text_len(rest);
            int ok = text_equal(op, "write") ? vfs_write_file(first, rest, len) : vfs_append_file(first, rest, len);
            if (ok == 0) {
                rc = 0;
            } else {
                set_error("App file operation failed.");
            }
        }
    } else if (text_equal(op, "truncate")) {
        rest = next_word(rest, second, sizeof(second));
        unsigned int size = 0;
        if (parse_uint(second, &size) != 0) {
            set_error("Invalid truncate size.");
        } else if (deny_if_blocked(first, VFS_OP_WRITE) == 0) {
            if (vfs_truncate_file(first, size) == 0) {
                rc = 0;
            } else {
                set_error("App file operation failed.");
            }
        }
    } else if (text_equal(op, "remove") || text_equal(op, "rm")) {
        if (deny_if_blocked(first, VFS_OP_WRITE) == 0) {
            if (vfs_delete_file(first) == 0) {
                rc = 0;
            } else {
                set_error("App file operation failed.");
            }
        }
    } else if (text_equal(op, "stat")) {
        if (deny_if_blocked(first, VFS_OP_READ) == 0) {
            struct vfs_file_info info;
            if (vfs_stat(first, &info) == 0) {
                size_t pos = 0;
                if (out != 0 && cap > 0) {
                    out[0] = '\0';
                    append_out(out, cap, &pos, "name=");
                    append_out(out, cap, &pos, info.name);
                    append_out(out, cap, &pos, " type=");
                    append_out(out, cap, &pos, info.type == VFS_TYPE_DIR ? "dir" : "file");
                    append_out(out, cap, &pos, " size=");
                    append_out_uint(out, cap, &pos, info.size);
                }
                if (out_len != 0) {
                    *out_len = pos;
                }
                rc = 0;
            } else {
                set_error("App file operation failed.");
            }
        }
    } else if (text_equal(op, "rename") || text_equal(op, "copy")) {
        rest = next_word(rest, second, sizeof(second));
        int src_op = text_equal(op, "copy") ? VFS_OP_READ : VFS_OP_WRITE;
        if (second[0] == '\0') {
            set_error("App file operation failed.");
        } else if (deny_if_blocked(first, src_op) == 0 && deny_if_blocked(second, VFS_OP_WRITE) == 0) {
            int ok = text_equal(op, "copy") ? vfs_copy_file(first, second) : vfs_rename_file(first, second);
            if (ok == 0) {
                rc = 0;
            } else {
                set_error("App file operation failed.");
            }
        }
    } else if (text_equal(op, "mkdir")) {
        if (deny_if_blocked(first, VFS_OP_WRITE) == 0) {
            if (vfs_mkdir(first) == 0) {
                rc = 0;
            } else {
                set_error("App file operation failed.");
            }
        }
    } else if (text_equal(op, "rmdir")) {
        if (deny_if_blocked(first, VFS_OP_WRITE) == 0) {
            if (vfs_rmdir(first, 1) == 0) {
                rc = 0;
            } else {
                set_error("App file operation failed.");
            }
        }
    } else {
        set_error("Unknown app file operation.");
    }
    end_app();
    do { __typeof__(rc) lock_rc = (rc); spinlock_release(&store_lock); return lock_rc; } while (0);
}
