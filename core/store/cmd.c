#include "internal.h"
#include "../shell.h"
#include "../../net/net.h"
#include "../../drivers/console/console.h"
#include "../auth.h"

const char *next_store_token(const char *p, char *out, size_t cap) {
    if (p == 0) {
        out[0] = '\0';
        return "";
    }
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

void store_emit_label(const char *s) {
    if (!shell_is_capturing()) {
        console_puts("\x1b[38;2;210;153;34m");
    }
    shell_emit_raw_puts(s);
    if (!shell_is_capturing()) {
        console_puts("\x1b[38;2;126;231;135m");
    }
}

void store_emit_data(const char *s) {
    if (!shell_is_capturing()) {
        console_puts("\x1b[38;2;126;231;135m");
    }
    shell_emit_raw_puts(s);
}

void store_emit_dec(unsigned int value) {
    if (!shell_is_capturing()) {
        console_puts("\x1b[38;2;126;231;135m");
    }
    shell_emit_raw_put_dec(value);
}

void store_print_error(void) {
    store_emit_label("Store error: ");
    store_emit_data(store_last_error());
    store_emit_data("\n");
}

int store_execute_command(const char *args) {
    spinlock_acquire(&store_lock);
    char op[24];
    char name[32];
    const char *arg = args == 0 ? "" : args;
    while (*arg == ' ') {
        arg++;
    }
    if (arg[0] == 's' && arg[1] == 't' && arg[2] == 'o' && arg[3] == 'r' && arg[4] == 'e' &&
        (arg[5] == ' ' || arg[5] == '\0')) {
        arg += 5;
        while (*arg == ' ') {
            arg++;
        }
    }
    const char *rest = next_store_token(arg, op, sizeof(op));
    (void)next_store_token(rest, name, sizeof(name));
    if (op[0] == '\0') {
        store_emit_label("Usage: list|check|install|update|apply|uninstall|unsigned|policy|acl|exec\n");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (text_equal(op, "list")) {
        struct store_catalog_entry entries[STORE_CATALOG_MAX];
        size_t count = 0;
        if (store_list(entries, STORE_CATALOG_MAX, &count) != 0) {
            store_print_error();
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        store_emit_label("Catalog: ");
        store_emit_dec((unsigned int)count);
        store_emit_data("\n");
        for (size_t i = 0; i < count; i++) {
            store_emit_data("  ");
            store_emit_data(entries[i].name);
            store_emit_label(" version=");
            store_emit_dec(entries[i].version);
            store_emit_label(entries[i].signed_package ? " signed" : " unsigned");
            store_emit_label(" installed=");
            store_emit_dec((unsigned int)entries[i].installed);
            if (entries[i].installed) {
                store_emit_label(" local=");
                store_emit_dec(entries[i].installed_version);
                if (!text_equal(entries[i].name, "system")) {
                    char dir[64];
                    app_dir_path(entries[i].name, dir, sizeof(dir));
                    store_emit_label(" dir=");
                    store_emit_data(dir);
                }
            }
            if (entries[i].pending) {
                store_emit_label(" pending=");
                store_emit_dec(entries[i].pending_version);
            }
            if ((text_equal(entries[i].name, "system") || text_equal(entries[i].name, "store")) &&
                entries[i].version > entries[i].installed_version) {
                store_emit_label(" available=");
                store_emit_dec(entries[i].version);
            }
            store_emit_data("\n");
        }
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (text_equal(op, "check")) {
        struct store_system_status status;
        if (store_check(&status) != 0) {
            store_print_error();
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        store_emit_data("system");
        store_emit_label(" current=");
        store_emit_dec(status.current_version);
        store_emit_label(" available=");
        store_emit_dec(status.available_version);
        store_emit_label(" status=");
        store_emit_data(status.update_available ? "available" : "current");
        store_emit_data("\n");
        if (status.pending) {
            store_emit_label("pending=");
            store_emit_dec(status.pending_version);
            store_emit_label(" path=");
            store_emit_data(STORE_SYSTEM_STAGE_PATH);
            store_emit_label(" boot=");
            store_emit_data(STORE_SYSTEM_BOOT_PATH);
            store_emit_data("\n");
        }
        struct store_catalog_entry entries[STORE_CATALOG_MAX];
        size_t count = 0;
        if (store_list(entries, STORE_CATALOG_MAX, &count) != 0) {
            store_print_error();
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        unsigned int store_local = STORE_APP_VERSION;
        unsigned int store_available = STORE_APP_VERSION;
        int store_seen = 0;
        for (size_t i = 0; i < count; i++) {
            if (text_equal(entries[i].name, "store")) {
                store_local = entries[i].installed_version;
                store_available = entries[i].version;
                store_seen = 1;
            }
        }
        if (!store_seen) {
            store_local = store_app_local_version();
            store_available = store_local;
        }
        store_emit_data("store");
        store_emit_label(" current=");
        store_emit_dec(store_local);
        store_emit_label(" available=");
        store_emit_dec(store_available);
        store_emit_label(" status=");
        store_emit_data(store_available > store_local ? "available" : "current");
        store_emit_data("\n");
        for (size_t i = 0; i < count; i++) {
            if (text_equal(entries[i].name, "system") || text_equal(entries[i].name, "store")) {
                continue;
            }
            if (entries[i].installed && entries[i].version > entries[i].installed_version) {
                store_emit_data(entries[i].name);
                store_emit_label(" current=");
                store_emit_dec(entries[i].installed_version);
                store_emit_label(" available=");
                store_emit_dec(entries[i].version);
                store_emit_label(" status=");
                store_emit_data("available");
                store_emit_data("\n");
            }
        }
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (text_equal(op, "install")) {
        if (name[0] == '\0') {
            store_emit_label("Usage: install <app>\n");
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        unsigned int version = 0;
        int signed_package = 0;
        if (store_install(name, &version, &signed_package) != 0) {
            store_print_error();
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        store_emit_label("Installed ");
        store_emit_data(name);
        store_emit_label(" version=");
        store_emit_dec(version);
        store_emit_label(signed_package ? " signed" : " unsigned");
        store_emit_data("\n");
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (text_equal(op, "update")) {
        unsigned int version = 0;
        int changed = 0;
        if (store_update(name, &version, &changed) != 0) {
            store_print_error();
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        if (!changed) {
            if (text_equal(name, "system") || name[0] == '\0') {
                store_emit_label("System is up to date");
                store_emit_label(" version=");
                store_emit_dec(name[0] == '\0' ? store_system_version() : version);
                store_emit_data("\n");
                if (name[0] != '\0') {
                    do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
                }
            }
            store_emit_label("Already current");
            if (name[0] != '\0') {
                store_emit_data(" ");
                store_emit_data(name);
                store_emit_label(" version=");
                store_emit_dec(version);
            }
            store_emit_data("\n");
            do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        if (text_equal(name, "system")) {
            store_emit_label("Staged ");
            store_emit_data("system");
            store_emit_label(" version=");
            store_emit_dec(version);
            store_emit_label(" path=");
            store_emit_data(STORE_SYSTEM_STAGE_PATH);
            store_emit_label(" boot=");
            store_emit_data(STORE_SYSTEM_BOOT_PATH);
            store_emit_label(" pending=");
            store_emit_data("reboot");
            store_emit_data("\n");
            store_emit_label("Place ");
            store_emit_data(STORE_SYSTEM_BOOT_PATH);
            store_emit_label(" at ");
            store_emit_data(STORE_SYSTEM_LIMINE_PATH);
            store_emit_label(" before reboot");
            store_emit_data("\n");
            do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        store_emit_label("Updated ");
        if (name[0] != '\0') {
            store_emit_data(name);
            store_emit_label(" version=");
            store_emit_dec(version);
        } else {
            store_emit_data("packages");
        }
        store_emit_data("\n");
        if (name[0] == '\0') {
            unsigned int pending_version = 0;
            char pending_path[64];
            if (store_system_pending(&pending_version, pending_path, sizeof(pending_path)) &&
                pending_version > store_system_version()) {
                store_emit_label("Staged ");
                store_emit_data("system");
                store_emit_label(" version=");
                store_emit_dec(pending_version);
                store_emit_label(" path=");
                store_emit_data(pending_path);
                store_emit_label(" boot=");
                store_emit_data(STORE_SYSTEM_BOOT_PATH);
                store_emit_label(" pending=");
                store_emit_data("reboot");
                store_emit_data("\n");
                store_emit_label("Place ");
                store_emit_data(STORE_SYSTEM_BOOT_PATH);
                store_emit_label(" at ");
                store_emit_data(STORE_SYSTEM_LIMINE_PATH);
                store_emit_label(" before reboot");
                store_emit_data("\n");
            }
        }
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (text_equal(op, "apply")) {
        unsigned int version = 0;
        if (store_apply(&version) != 0) {
            store_print_error();
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        store_emit_label("Prepared ");
        store_emit_data("system");
        store_emit_label(" version=");
        store_emit_dec(version);
        store_emit_label(" path=");
        store_emit_data(STORE_SYSTEM_BOOT_PATH);
        store_emit_label(" source=");
        store_emit_data(STORE_SYSTEM_STAGE_PATH);
        store_emit_data("\n");
        store_emit_label("Place ");
        store_emit_data(STORE_SYSTEM_BOOT_PATH);
        store_emit_label(" at ");
        store_emit_data(STORE_SYSTEM_LIMINE_PATH);
        store_emit_label(" before reboot");
        store_emit_data("\n");
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (text_equal(op, "uninstall")) {
        if (name[0] == '\0') {
            store_emit_label("Usage: uninstall <app>\n");
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        if (store_uninstall(name) != 0) {
            store_print_error();
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        store_emit_label("Uninstalled ");
        store_emit_data(name);
        store_emit_data("\n");
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (text_equal(op, "unsigned")) {
        if (text_equal(name, "on")) {
            if (store_set_unsigned_allowed(1) != 0) {
                store_print_error();
                do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
            }
        } else if (text_equal(name, "off")) {
            if (store_set_unsigned_allowed(0) != 0) {
                store_print_error();
                do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
            }
        }
        store_emit_label("Unsigned packages: ");
        store_emit_data(store_unsigned_allowed() ? "allowed" : "blocked");
        store_emit_data("\n");
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (text_equal(op, "policy") || text_equal(op, "acl")) {
        char action[24];
        char value[16];
        const char *tail = next_store_token(rest, action, sizeof(action));
        (void)next_store_token(tail, value, sizeof(value));
        if (text_equal(action, "unsigned")) {
            if (text_equal(value, "on")) {
                if (store_set_unsigned_allowed(1) != 0) {
                    store_print_error();
                    do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
                }
            } else if (text_equal(value, "off")) {
                if (store_set_unsigned_allowed(0) != 0) {
                    store_print_error();
                    do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
                }
            }
        } else if (text_equal(action, "restrict")) {
            if (text_equal(value, "on")) {
                if (store_set_unsigned_restrict(1) != 0) {
                    store_print_error();
                    do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
                }
            } else if (text_equal(value, "off")) {
                if (store_set_unsigned_restrict(0) != 0) {
                    store_print_error();
                    do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
                }
            }
        } else if (text_equal(action, "signed")) {
            if (text_equal(value, "on")) {
                if (store_set_signed_protect(1) != 0) {
                    store_print_error();
                    do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
                }
            } else if (text_equal(value, "off")) {
                if (store_set_signed_protect(0) != 0) {
                    store_print_error();
                    do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
                }
            }
        } else if (action[0] != '\0') {
            store_emit_label("Usage: policy [unsigned|restrict|signed] [on|off]\n");
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        store_emit_label("Unsigned packages: ");
        store_emit_data(store_unsigned_allowed() ? "allowed" : "blocked");
        store_emit_data("\n");
        store_emit_label("Unsigned path restriction: ");
        store_emit_data(store_unsigned_restrict() ? "enforced" : "relaxed");
        store_emit_data("\n");
        store_emit_label("Signed protected access: ");
        store_emit_data(store_signed_protect() ? "permitted" : "blocked");
        store_emit_data("\n");
        store_emit_label("Protected paths: ");
        store_emit_dec((unsigned int)vfs_protected_count());
        store_emit_data("\n");
        for (size_t i = 0; i < vfs_protected_count(); i++) {
            store_emit_data("  ");
            store_emit_data(vfs_protected_name(i));
            store_emit_data("\n");
        }
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (text_equal(op, "exec")) {
        char out[STORE_PAYLOAD_MAX];
        size_t out_len = 0;
        if (store_app_command(rest, out, sizeof(out), &out_len) != 0) {
            store_print_error();
            do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
        }
        store_emit_label("App result: ");
        if (out_len > 0) {
            store_emit_data(out);
            if (out[out_len - 1U] != '\n') {
                store_emit_data("\n");
            }
        } else {
            store_emit_data("ok");
            store_emit_data("\n");
        }
        do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    store_emit_label("Usage: list|check|install|update|apply|uninstall|unsigned|policy|acl|exec\n");
    do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
}
