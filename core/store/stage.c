#include "internal.h"
#include "../auth.h"

int store_stage_reject_install(const char *name) {
    return name != 0 && text_equal(name, "system");
}

int store_stage_reject_uninstall(const char *name) {
    return name != 0 && text_equal(name, "system");
}

const char *store_stage_session_user(void) {
    return auth_current_user();
}

int payload_is_elf(const char *payload, size_t len) {
    if (payload == 0 || len < 20U) {
        return 0;
    }
    const unsigned char *bytes = (const unsigned char *)payload;
    if (bytes[0] != 0x7FU || bytes[1] != (unsigned char)'E' || bytes[2] != (unsigned char)'L' ||
        bytes[3] != (unsigned char)'F') {
        return 0;
    }
    if (bytes[4] != 2U || bytes[5] != 1U) {
        return 0;
    }
    if (bytes[18] != 62U || bytes[19] != 0U) {
        return 0;
    }
    return 1;
}

int text_contains(const char *hay, const char *needle) {
    size_t i = 0;
    if (hay == 0 || needle == 0 || needle[0] == '\0') {
        return 0;
    }
    while (hay[i] != '\0') {
        size_t k = 0;
        while (needle[k] != '\0' && hay[i + k] == needle[k]) {
            k++;
        }
        if (needle[k] == '\0') {
            return 1;
        }
        i++;
    }
    return 0;
}

int verify_boot_image(void) {
    char staged[STORE_PAYLOAD_MAX];
    char boot[STORE_PAYLOAD_MAX];
    size_t staged_len = 0;
    size_t boot_len = 0;
    if (vfs_read_file(STORE_SYSTEM_STAGE_PATH, staged, sizeof(staged), &staged_len) != 0) {
        set_error("No staged system update.");
        return -1;
    }
    if (vfs_read_file(STORE_SYSTEM_BOOT_PATH, boot, sizeof(boot), &boot_len) != 0) {
        set_error("Boot image missing.");
        return -1;
    }
    if (staged_len == 0 || staged_len != boot_len || !payload_is_elf(staged, staged_len)) {
        set_error("Staged boot image mismatch.");
        return -1;
    }
    for (size_t i = 0; i < staged_len; i++) {
        if (staged[i] != boot[i]) {
            set_error("Staged boot image mismatch.");
            return -1;
        }
    }
    return 0;
}

int verify_pending_state(void) {
    char buf[192];
    size_t len = 0;
    if (vfs_read_file(STORE_SYSTEM_PENDING_PATH, buf, sizeof(buf) - 1U, &len) != 0 || len == 0) {
        set_error("System pending state missing.");
        return -1;
    }
    buf[len] = '\0';
    if (!text_contains(buf, STORE_SYSTEM_STAGE_PATH) ||
        !text_contains(buf, STORE_SYSTEM_BOOT_PATH) ||
        !text_contains(buf, STORE_SYSTEM_LIMINE_PATH)) {
        set_error("System pending state is inconsistent.");
        return -1;
    }
    if (verify_boot_image() != 0) {
        return -1;
    }
    {
        char staged[STORE_PAYLOAD_MAX];
        size_t staged_len = 0;
        uint32_t expect;
        uint32_t stored = 0;
        size_t i;
        int found = 0;
        if (vfs_read_file(STORE_SYSTEM_STAGE_PATH, staged, sizeof(staged), &staged_len) != 0) {
            set_error("No staged system update.");
            return -1;
        }
        expect = checksum_bytes(staged, staged_len);
        for (i = 0; i + 9U < len; i++) {
            if (buf[i] == 'c' && buf[i + 1U] == 'h' && buf[i + 2U] == 'e' &&
                buf[i + 3U] == 'c' && buf[i + 4U] == 'k' && buf[i + 5U] == 's' &&
                buf[i + 6U] == 'u' && buf[i + 7U] == 'm' && buf[i + 8U] == ' ') {
                i += 9U;
                while (i < len && buf[i] >= '0' && buf[i] <= '9') {
                    stored = stored * 10U + (uint32_t)(buf[i] - '0');
                    i++;
                    found = 1;
                }
                break;
            }
        }
        if (!found || stored != expect) {
            set_error("System pending checksum mismatch.");
            return -1;
        }
    }
    return 0;
}

int place_boot_image(void) {
    char buf[STORE_PAYLOAD_MAX];
    size_t len = 0;
    if (vfs_read_file(STORE_SYSTEM_STAGE_PATH, buf, sizeof(buf), &len) != 0) {
        set_error("No staged system update.");
        return -1;
    }
    if (!payload_is_elf(buf, len)) {
        set_error("System update payload is not an ELF image.");
        return -1;
    }
    if (ensure_parents(STORE_SYSTEM_BOOT_PATH) != 0) {
        set_error("Boot path prepare failed.");
        return -1;
    }
    {
        int attempt;
        for (attempt = 0; attempt < 2; attempt++) {
            if (vfs_write_file(STORE_SYSTEM_BOOT_PATH, buf, len) != 0) {
                continue;
            }
            if (verify_boot_image() == 0) {
                return 0;
            }
        }
    }
    set_error("Boot image write failed.");
    return -1;
}

int stage_system(const struct package_image *image) {
    if (image == 0 || image->payload_len == 0 || image->payload_len > STORE_PAYLOAD_MAX) {
        set_error("System update payload is not an ELF image.");
        return -1;
    }
    if (!payload_is_elf(image->payload, image->payload_len)) {
        set_error("System update payload is not an ELF image.");
        return -1;
    }
    if (ensure_parents(STORE_SYSTEM_STAGE_PATH) != 0) {
        set_error("System staging path failed.");
        return -1;
    }
    {
        int attempt;
        int staged_ok = 0;
        for (attempt = 0; attempt < 2; attempt++) {
            char staged[STORE_PAYLOAD_MAX];
            size_t staged_len = 0;
            size_t k;
            if (vfs_write_file(STORE_SYSTEM_STAGE_PATH, image->payload, image->payload_len) != 0) {
                continue;
            }
            if (vfs_read_file(STORE_SYSTEM_STAGE_PATH, staged, sizeof(staged), &staged_len) != 0 ||
                staged_len != image->payload_len) {
                continue;
            }
            for (k = 0; k < staged_len; k++) {
                if (staged[k] != image->payload[k]) {
                    break;
                }
            }
            if (k == staged_len) {
                staged_ok = 1;
                break;
            }
        }
        if (!staged_ok) {
            set_error("System staging read-back failed.");
            return -1;
        }
    }
    if (place_boot_image() != 0) {
        (void)vfs_delete_file(STORE_SYSTEM_STAGE_PATH);
        return -1;
    }
    char pending[160];
    size_t pos = 0;
    pending[0] = '\0';
    append_uint(pending, sizeof(pending), &pos, image->version);
    append_text(pending, sizeof(pending), &pos, "\n");
    append_text(pending, sizeof(pending), &pos, STORE_SYSTEM_STAGE_PATH);
    append_text(pending, sizeof(pending), &pos, "\n");
    append_text(pending, sizeof(pending), &pos, STORE_SYSTEM_BOOT_PATH);
    append_text(pending, sizeof(pending), &pos, "\n");
    append_text(pending, sizeof(pending), &pos, STORE_SYSTEM_LIMINE_PATH);
    append_text(pending, sizeof(pending), &pos, "\n");
    append_text(pending, sizeof(pending), &pos, "checksum ");
    append_uint(pending, sizeof(pending), &pos, checksum_bytes(image->payload, image->payload_len));
    append_text(pending, sizeof(pending), &pos, "\n");
    if (vfs_write_file(STORE_SYSTEM_PENDING_PATH, pending, pos) != 0) {
        (void)vfs_delete_file(STORE_SYSTEM_STAGE_PATH);
        (void)vfs_delete_file(STORE_SYSTEM_BOOT_PATH);
        set_error("System pending state write failed.");
        return -1;
    }
    {
        char check[192];
        size_t got = 0;
        size_t k;
        if (vfs_read_file(STORE_SYSTEM_PENDING_PATH, check, sizeof(check), &got) != 0 || got != pos) {
            (void)vfs_delete_file(STORE_SYSTEM_STAGE_PATH);
            (void)vfs_delete_file(STORE_SYSTEM_BOOT_PATH);
            (void)vfs_delete_file(STORE_SYSTEM_PENDING_PATH);
            set_error("System pending state read-back failed.");
            return -1;
        }
        for (k = 0; k < pos; k++) {
            if (check[k] != pending[k]) {
                (void)vfs_delete_file(STORE_SYSTEM_STAGE_PATH);
                (void)vfs_delete_file(STORE_SYSTEM_BOOT_PATH);
                (void)vfs_delete_file(STORE_SYSTEM_PENDING_PATH);
                set_error("System pending state read-back failed.");
                return -1;
            }
        }
    }
    if (verify_pending_state() != 0) {
        (void)vfs_delete_file(STORE_SYSTEM_STAGE_PATH);
        (void)vfs_delete_file(STORE_SYSTEM_BOOT_PATH);
        (void)vfs_delete_file(STORE_SYSTEM_PENDING_PATH);
        return -1;
    }
    return 0;
}

int store_apply_staged(unsigned int *out_version) {
    spinlock_acquire(&store_lock);
    last_error[0] = '\0';
    if (!auth_is_admin()) {
        set_error("Administrator privilege required.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (!vfs_is_mounted()) {
        set_error("Filesystem not mounted.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    unsigned int version = 0;
    if (!store_system_pending(&version, 0, 0)) {
        set_error("No staged system update.");
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    auth_begin_bypass();
    int placed = place_boot_image();
    if (placed == 0 && verify_pending_state() != 0) {
        placed = -1;
    }
    auth_end_bypass();
    if (placed != 0) {
        do { __typeof__(-1) lock_rc = (-1); spinlock_release(&store_lock); return lock_rc; } while (0);
    }
    if (out_version != 0) {
        *out_version = version;
    }
    do { __typeof__(0) lock_rc = (0); spinlock_release(&store_lock); return lock_rc; } while (0);
}

int update_system(unsigned int *out_version, int *out_changed) {
    struct package_image image;
    if (download_package_ex("system", &image, 1) != 0) {
        return -1;
    }
    if (image.version <= STORE_SYSTEM_VERSION) {
        if (out_version != 0) {
            *out_version = STORE_SYSTEM_VERSION;
        }
        if (out_changed != 0) {
            *out_changed = 0;
        }
        return 0;
    }
    if (stage_system(&image) != 0) {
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

int store_system_pending(unsigned int *out_version, char *out_path, size_t path_cap) {
    char buf[160];
    size_t len = 0;
    spinlock_acquire(&store_lock);
    if (!vfs_is_mounted()) {
        spinlock_release(&store_lock);
        return 0;
    }
    if (vfs_read_file(STORE_SYSTEM_PENDING_PATH, buf, sizeof(buf) - 1U, &len) != 0) {
        spinlock_release(&store_lock);
        return 0;
    }
    buf[len] = '\0';
    unsigned int version = 0;
    size_t i = 0;
    while (i < len && (buf[i] < '0' || buf[i] > '9')) {
        i++;
    }
    if (i >= len) {
        spinlock_release(&store_lock);
        return 0;
    }
    while (i < len && buf[i] >= '0' && buf[i] <= '9') {
        version = (version * 10U) + (unsigned int)(buf[i] - '0');
        i++;
    }
    if (version == 0) {
        spinlock_release(&store_lock);
        return 0;
    }
    if (!text_contains(buf, STORE_SYSTEM_STAGE_PATH) ||
        !text_contains(buf, STORE_SYSTEM_BOOT_PATH) ||
        !text_contains(buf, STORE_SYSTEM_LIMINE_PATH)) {
        spinlock_release(&store_lock);
        return 0;
    }
    if (out_version != 0) {
        *out_version = version;
    }
    if (out_path != 0 && path_cap > 0) {
        copy_text(out_path, STORE_SYSTEM_STAGE_PATH, path_cap);
    }
    spinlock_release(&store_lock);
    return 1;
}

