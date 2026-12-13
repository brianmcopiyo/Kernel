#include "internal.h"
#include "../shell.h"
#include "../../net/net.h"
#include "../../drivers/console/console.h"
#include "../auth.h"

void store_normalize_path(const char *src, char *dst, size_t dst_cap) {
    if (dst == 0 || dst_cap == 0) {
        return;
    }
    if (vfs_normalize_path(src, dst, dst_cap) != 0) {
        dst[0] = '\0';
    }
}

int store_is_protected_path(const char *norm_path) {
    return vfs_path_protected(norm_path);
}

int read_manifest_exec(const char *name, char *out, size_t cap) {
    out[0] = '\0';
    char dir[64];
    app_dir_path(name, dir, sizeof(dir));
    char path[96];
    size_t pos = 0;
    path[0] = '\0';
    append_text(path, sizeof(path), &pos, dir);
    append_text(path, sizeof(path), &pos, "/manifest.cfg");
    char buf[256];
    size_t len = 0;
    if (vfs_read_file(path, buf, sizeof(buf) - 1U, &len) != 0) {
        return -1;
    }
    buf[len] = '\0';
    size_t i = 0;
    while (i < len) {
        if ((i == 0 || buf[i - 1U] == '\n') && i + 5U <= len &&
            buf[i] == 'e' && buf[i + 1U] == 'x' && buf[i + 2U] == 'e' && buf[i + 3U] == 'c' && buf[i + 4U] == '=') {
            size_t n = 0;
            i += 5U;
            while (i < len && buf[i] != '\n' && buf[i] != '\r' && n + 1U < cap) {
                out[n++] = buf[i++];
            }
            out[n] = '\0';
            return n > 0 ? 0 : -1;
        }
        i++;
    }
    return -1;
}

int store_launch_registered_app(const char *app_name, const char *args) {
    spinlock_acquire(&store_lock);
    if (app_name == 0 || app_name[0] == '\0') {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (text_equal(app_name, "store")) {
        store_set_session_active(1);
        if (args != 0 && args[0] != '\0') {
            do { __typeof__(store_execute_command(args)) lock_rc = (store_execute_command(args)); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (load_registry() != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    int idx = find_installed(app_name);
    if (idx < 0 && !text_equal(app_name, "system")) {
        set_error("App not installed.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (!text_equal(app_name, "system")) {
        char manifest[96];
        size_t mpos = 0;
        manifest[0] = '\0';
        append_text(manifest, sizeof(manifest), &mpos, "/apps/");
        append_text(manifest, sizeof(manifest), &mpos, app_name);
        append_text(manifest, sizeof(manifest), &mpos, "/manifest.cfg");
        if (vfs_find_file(manifest, 0) == 0 &&
            !auth_check_file_access(auth_current_user(), manifest, 0)) {
            set_error("Permission denied.");
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
    }
    char exec_cmd[96];
    if (read_manifest_exec(app_name, exec_cmd, sizeof(exec_cmd)) == 0) {
        char full[128];
        size_t pos = 0;
        full[0] = '\0';
        append_text(full, sizeof(full), &pos, exec_cmd);
        if (args != 0 && args[0] != '\0') {
            append_text(full, sizeof(full), &pos, " ");
            append_text(full, sizeof(full), &pos, args);
        }
        {
            int launch_rc;
            spinlock_release(&store_lock);
            launch_rc = shell_execute_line(full);
            return launch_rc;
        }
    }
    store_emit_label("App ");
    store_emit_data(app_name);
    store_emit_label(" dir=");
    if (text_equal(app_name, "system")) {
        store_emit_data("/boot");
    } else {
        char dir[64];
        app_dir_path(app_name, dir, sizeof(dir));
        store_emit_data(dir);
    }
    store_emit_data("\n");
    do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
}

int store_is_session_active(void) {
    spinlock_acquire(&store_lock);
    do { __typeof__(session_active) lock_rc = (session_active); spinlock_release(&store_lock); return lock_rc; } while (0);
}

void store_set_session_active(int active) {
    const char *session_user = store_stage_session_user();
    int session_uid = auth_current_uid();
    (void)session_user;
    (void)session_uid;
    spinlock_acquire(&store_lock);
    session_active = active ? 1 : 0;
    spinlock_release(&store_lock);
}

int store_check_path_access(const char *app_name, const char *path, int is_write) {
    spinlock_acquire(&store_lock);
    if (app_name == 0 || path == 0 || app_name[0] == '\0' || path[0] == '\0') {
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (!auth_check_file_access(auth_current_user(), path, is_write)) {
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (load_registry() != 0) {
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    int idx = find_installed(app_name);
    char allow[96];
    allow[0] = '\0';
    int signed_package = 0;
    if (idx >= 0) {
        signed_package = installed_table[idx].signed_package;
        load_allow(app_name, allow, sizeof(allow));
    } else if (text_equal(app_name, "store") || text_equal(app_name, "system")) {
        signed_package = 1;
    } else {
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    vfs_set_app_policy(signed_package, allow);
    int allowed = vfs_path_allowed(path, is_write ? VFS_OP_WRITE : VFS_OP_READ);
    vfs_set_app_policy(0, "");
    do { __typeof__(allowed) lock_rc = (allowed); spinlock_release(&store_lock); return lock_rc; } while (0);
}
