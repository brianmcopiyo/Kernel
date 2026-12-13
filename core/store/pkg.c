#include "internal.h"
#include "../shell.h"
#include "../../net/net.h"
#include "../../drivers/console/console.h"
#include "../auth.h"

int store_check(struct store_system_status *out_status) {
    spinlock_acquire(&store_lock);
    last_error[0] = '\0';
    if (out_status == 0) {
        set_error("Invalid system check.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    struct store_catalog_entry entries[STORE_CATALOG_MAX];
    size_t count = 0;
    if (store_list(entries, STORE_CATALOG_MAX, &count) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    out_status->current_version = STORE_SYSTEM_VERSION;
    out_status->available_version = STORE_SYSTEM_VERSION;
    out_status->update_available = 0;
    out_status->pending = 0;
    out_status->pending_version = 0;
    for (size_t i = 0; i < count; i++) {
        if (text_equal(entries[i].name, "system")) {
            out_status->available_version = entries[i].version;
            out_status->update_available = entries[i].version > STORE_SYSTEM_VERSION ? 1 : 0;
            out_status->pending = entries[i].pending;
            out_status->pending_version = entries[i].pending_version;
            break;
        }
    }
    do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
}

void drop_sidecars(const char *name) {
    char path[40];
    sidecar_path(name, ".acl", path, sizeof(path));
    (void)vfs_delete_file(path);
    sidecar_path(name, ".dst", path, sizeof(path));
    (void)vfs_delete_file(path);
    sidecar_path(name, ".idx", path, sizeof(path));
    (void)vfs_delete_file(path);
}

void rollback_image(const char *name, const struct package_image *image) {
    char path[40];
    package_path(name, path, sizeof(path));
    (void)vfs_delete_file(path);
    if (image->path[0] != '\0' && !text_equal(image->path, path)) {
        if (!vfs_path_protected(image->path) || vfs_path_allowed(image->path, VFS_OP_WRITE)) {
            (void)vfs_delete_file(image->path);
        }
    }
    for (size_t i = 0; i < image->entry_count; i++) {
        if (!image->entries[i].is_dir) {
            (void)vfs_delete_file(image->entries[i].path);
        }
    }
    for (size_t i = image->entry_count; i > 0; i--) {
        if (image->entries[i - 1U].is_dir) {
            (void)vfs_rmdir(image->entries[i - 1U].path, 0);
        }
    }
    drop_sidecars(name);
}

int ensure_parents(const char *path) {
    char current[VFS_PATH_MAX];
    size_t n = 0;
    size_t start = 0;
    if (path[0] == '/') {
        current[n++] = '/';
        start = 1;
    }
    for (size_t i = start; path[i] != '\0'; i++) {
        if (path[i] == '/' || path[i] == '\\') {
            current[n] = '\0';
            if (n > 0 && !(n == 1U && current[0] == '/')) {
                struct vfs_file_info info;
                if (vfs_stat(current, &info) != 0) {
                    if (vfs_mkdir(current) != 0) {
                        return -1;
                    }
                }
            }
            if (n + 1U < sizeof(current)) {
                current[n++] = '/';
            }
            continue;
        }
        if (n + 1U < sizeof(current)) {
            current[n++] = path[i];
        }
    }
    current[n] = '\0';
    return 0;
}

int extract_image(const char *name, const struct package_image *image) {
    char path[40];
    package_path(name, path, sizeof(path));
    vfs_set_app_policy(image->signed_package, image->allow);
    int failed = 0;
    if (image->path[0] != '\0' && !text_equal(image->path, path)) {
        if (ensure_parents(image->path) != 0) {
            failed = 1;
        }
    }
    for (size_t i = 0; !failed && i < image->entry_count; i++) {
        if (ensure_parents(image->entries[i].path) != 0) {
            failed = 1;
        }
    }
    vfs_set_restricted(1);
    if (!failed && vfs_write_file(path, image->payload, image->payload_len) != 0) {
        failed = 1;
    }
    if (!failed && image->path[0] != '\0' && !text_equal(image->path, path)) {
        if (vfs_write_file(image->path, image->payload, image->payload_len) != 0) {
            failed = 1;
        }
    }
    for (size_t i = 0; !failed && i < image->entry_count; i++) {
        if (image->entries[i].is_dir) {
            if (vfs_mkdir(image->entries[i].path) != 0) {
                failed = 1;
            }
        } else if (vfs_write_file(image->entries[i].path, image->entries[i].content, image->entries[i].content_len) != 0) {
            failed = 1;
        }
    }
    vfs_set_restricted(0);
    if (failed) {
        rollback_image(name, image);
        set_error("Package extraction failed.");
        return -1;
    }
    if (image->allow[0] != '\0') {
        sidecar_path(name, ".acl", path, sizeof(path));
        if (vfs_write_file(path, image->allow, text_len(image->allow)) != 0) {
            rollback_image(name, image);
            set_error("Package write failed.");
            return -1;
        }
    }
    package_path(name, path, sizeof(path));
    if (!text_equal(image->path, path)) {
        char dst[40];
        sidecar_path(name, ".dst", dst, sizeof(dst));
        if (vfs_write_file(dst, image->path, text_len(image->path)) != 0) {
            rollback_image(name, image);
            set_error("Package write failed.");
            return -1;
        }
    }
    if (image->entry_count > 0) {
        char idx_body[STORE_PAYLOAD_MAX];
        size_t idx_pos = 0;
        idx_body[0] = '\0';
        for (size_t i = 0; i < image->entry_count; i++) {
            append_text(idx_body, sizeof(idx_body), &idx_pos, image->entries[i].path);
            append_text(idx_body, sizeof(idx_body), &idx_pos, "\n");
        }
        char idx_path[40];
        sidecar_path(name, ".idx", idx_path, sizeof(idx_path));
        if (vfs_write_file(idx_path, idx_body, idx_pos) != 0) {
            rollback_image(name, image);
            set_error("Package write failed.");
            return -1;
        }
    }
    return 0;
}

int store_apply(unsigned int *out_version) {
    return store_apply_staged(out_version);
}

int store_install(const char *name, unsigned int *out_version, int *out_signed) {
    spinlock_acquire(&store_lock);
    last_error[0] = '\0';
    if (!auth_is_admin()) {
        set_error("Administrator privilege required.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (load_registry() != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (!name_ok(name)) {
        set_error("Invalid package name.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (store_stage_reject_install(name)) {
        set_error("The system package is built in.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (text_equal(name, "store")) {
        set_error("Package already installed.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (find_installed(name) >= 0) {
        set_error("Package already installed.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    struct package_image image;
    if (download_package(name, &image) != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    auth_begin_bypass();
    int installed = write_installed(name, &image, 0);
    auth_end_bypass();
    if (installed != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (out_version != 0) {
        *out_version = image.version;
    }
    if (out_signed != 0) {
        *out_signed = image.signed_package;
    }
    do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
}

int remove_path_allowed(const char *path) {
    if (path == 0 || path[0] == '\0') {
        return 0;
    }
    if (!vfs_path_protected(path)) {
        return 1;
    }
    return vfs_path_allowed(path, VFS_OP_WRITE);
}

void remove_owned_files(const char *name) {
    char path[40];
    char buf[STORE_PAYLOAD_MAX];
    size_t len = 0;
    int idx = find_installed(name);
    char allow[96];
    load_allow(name, allow, sizeof(allow));
    if (idx >= 0) {
        vfs_set_app_policy(installed_table[idx].signed_package, allow);
    } else {
        vfs_set_app_policy(0, "");
    }
    vfs_set_restricted(1);
    sidecar_path(name, ".idx", path, sizeof(path));
    if (vfs_read_file(path, buf, sizeof(buf) - 1U, &len) == 0) {
        buf[len] = '\0';
        size_t i = 0;
        char items[STORE_ARCHIVE_MAX][VFS_PATH_MAX];
        size_t count = 0;
        while (i < len && count < STORE_ARCHIVE_MAX) {
            size_t n = 0;
            while (i < len && buf[i] != '\n' && buf[i] != '\r') {
                if (n + 1U < VFS_PATH_MAX) {
                    items[count][n++] = buf[i];
                }
                i++;
            }
            items[count][n] = '\0';
            while (i < len && (buf[i] == '\n' || buf[i] == '\r')) {
                i++;
            }
            if (n > 0) {
                count++;
            }
        }
        for (size_t k = 0; k < count; k++) {
            if (!remove_path_allowed(items[k])) {
                continue;
            }
            if (vfs_delete_file(items[k]) != 0) {
                (void)vfs_rmdir(items[k], 0);
            }
        }
    }
    sidecar_path(name, ".dst", path, sizeof(path));
    if (vfs_read_file(path, buf, sizeof(buf) - 1U, &len) == 0) {
        buf[len] = '\0';
        if (remove_path_allowed(buf)) {
            (void)vfs_delete_file(buf);
        }
    }
    vfs_set_restricted(0);
    vfs_set_app_policy(0, "");
    package_path(name, path, sizeof(path));
    (void)vfs_delete_file(path);
    drop_sidecars(name);
}

unsigned int store_app_local_version(void) {
    int idx = find_installed("store");
    if (idx >= 0) {
        return installed_table[idx].version;
    }
    return STORE_APP_VERSION;
}

int update_store_app(unsigned int *out_version, int *out_changed) {
    unsigned int local = store_app_local_version();
    struct package_image image;
    if (download_package("store", &image) != 0) {
        return -1;
    }
    if (image.version <= local) {
        if (out_version != 0) {
            *out_version = local;
        }
        if (out_changed != 0) {
            *out_changed = 0;
        }
        return 0;
    }
    if (find_installed("store") >= 0) {
        drop_sidecars("store");
        if (write_installed("store", &image, 1) != 0) {
            return -1;
        }
    } else if (write_installed("store", &image, 0) != 0) {
        return -1;
    }
    if (out_version != 0) {
        *out_version = image.version;
    }
    if (out_changed != 0) {
        *out_changed = 1;
    }
    return 0;
}

int update_one(const char *name, unsigned int *out_version, int *out_changed) {
    int idx = find_installed(name);
    if (idx < 0) {
        set_error("Package not installed.");
        return -1;
    }
    struct package_image image;
    if (download_package(name, &image) != 0) {
        return -1;
    }
    if (image.version <= installed_table[idx].version) {
        if (out_version != 0) {
            *out_version = installed_table[idx].version;
        }
        if (out_changed != 0) {
            *out_changed = 0;
        }
        return 0;
    }
    drop_sidecars(name);
    if (write_installed(name, &image, 1) != 0) {
        return -1;
    }
    if (out_version != 0) {
        *out_version = image.version;
    }
    if (out_changed != 0) {
        *out_changed = 1;
    }
    return 0;
}

int store_update(const char *name, unsigned int *out_version, int *out_changed) {
    spinlock_acquire(&store_lock);
    last_error[0] = '\0';
    if (!auth_is_admin()) {
        set_error("Administrator privilege required.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    auth_begin_bypass();
    if (load_registry() != 0) {
        auth_end_bypass();
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (name != 0 && name[0] != '\0') {
        int rc = 0;
        if (text_equal(name, "system")) {
            rc = update_system(out_version, out_changed);
        } else if (text_equal(name, "store")) {
            rc = update_store_app(out_version, out_changed);
        } else {
            rc = update_one(name, out_version, out_changed);
        }
        auth_end_bypass();
        do { __typeof__(rc) lock_rc = (rc); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    int changed_any = 0;
    unsigned int last_version = 0;
    unsigned int system_version = 0;
    int system_changed = 0;
    if (update_system(&system_version, &system_changed) != 0) {
        if (!text_equal(last_error, "Package not found.")) {
            auth_end_bypass();
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        last_error[0] = '\0';
        system_changed = 0;
    }
    if (system_changed) {
        changed_any = 1;
        last_version = system_version;
    }
    unsigned int store_version = 0;
    int store_changed = 0;
    if (update_store_app(&store_version, &store_changed) != 0) {
        if (!text_equal(last_error, "Package not found.")) {
            auth_end_bypass();
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        last_error[0] = '\0';
        store_changed = 0;
    }
    if (store_changed) {
        changed_any = 1;
        last_version = store_version;
    }
    if (installed_count == 0) {
        if (out_changed != 0) {
            *out_changed = changed_any;
        }
        if (out_version != 0) {
            *out_version = changed_any ? last_version : STORE_SYSTEM_VERSION;
        }
        auth_end_bypass();
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    size_t count = installed_count;
    char names[STORE_CATALOG_MAX][STORE_NAME_MAX];
    for (size_t i = 0; i < count; i++) {
        copy_text(names[i], installed_table[i].name, sizeof(names[i]));
    }
    for (size_t i = 0; i < count; i++) {
        unsigned int version = 0;
        int changed = 0;
        if (update_one(names[i], &version, &changed) != 0) {
            auth_end_bypass();
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        if (changed) {
            changed_any = 1;
            last_version = version;
        }
    }
    if (out_changed != 0) {
        *out_changed = changed_any;
    }
    if (out_version != 0) {
        *out_version = last_version;
    }
    auth_end_bypass();
    do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
}

int store_uninstall(const char *name) {
    spinlock_acquire(&store_lock);
    last_error[0] = '\0';
    if (!auth_is_admin()) {
        set_error("Administrator privilege required.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (load_registry() != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (!name_ok(name)) {
        set_error("Invalid package name.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (store_stage_reject_uninstall(name)) {
        set_error("The system package cannot be uninstalled.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    int idx = find_installed(name);
    if (idx < 0) {
        set_error("Package not installed.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    auth_begin_bypass();
    remove_owned_files(name);
    remove_app_dir(name);
    for (size_t i = (size_t)idx; i + 1U < installed_count; i++) {
        installed_table[i] = installed_table[i + 1U];
    }
    installed_count--;
    if (save_registry() != 0) {
        auth_end_bypass();
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    int saved = save_app_registry();
    auth_end_bypass();
    do { __typeof__(saved) lock_rc = (saved); spinlock_release(&store_lock); return lock_rc; } while (0);
}
