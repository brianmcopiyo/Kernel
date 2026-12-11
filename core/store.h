#ifndef CORE_STORE_H
#define CORE_STORE_H

#include <stddef.h>

#define STORE_SYSTEM_VERSION 1
#define STORE_SELF_VERSION 1
#define STORE_MAX_NAME 32
#define STORE_MAX_PATH 192
#define STORE_MAX_ALLOW 8

typedef struct {
    char name[STORE_MAX_NAME];
    int version;
    int installed;
    int signed_pkg;
    int builtin;
    char dir_path[STORE_MAX_PATH];
    char entry_cmd[STORE_MAX_PATH];
    char allow_paths[STORE_MAX_ALLOW][STORE_MAX_PATH];
    int allow_count;
} store_package_t;

typedef struct {
    int allow_unsigned;
    int restrict_unsigned_reads;
    int allow_signed_protected;
} store_policy_t;

void store_init(void);
int store_execute_command(const char *args);
int store_is_session_active(void);
void store_set_session_active(int active);
int store_check_path_access(const char *app_name, const char *path, int is_write);
int store_launch_registered_app(const char *app_name, const char *args);
void store_normalize_path(const char *src, char *dst, size_t dst_cap);
int store_is_protected_path(const char *norm_path);

#define STORE_NAME_MAX 20U
#define STORE_VERSION_MAX 12U
#define STORE_CATALOG_MAX 8U
#define STORE_PAYLOAD_MAX 2048U
#define STORE_APP_VERSION 1U
#define STORE_SYSTEM_STAGE_PATH "/store/staging/kernel.elf"
#define STORE_SYSTEM_PENDING_PATH "/store/system.next"
#define STORE_SYSTEM_BOOT_PATH "/boot/kernel.elf"
#define STORE_SYSTEM_LIMINE_PATH "boot():/boot/kernel.elf"

struct store_catalog_entry {
    char name[STORE_NAME_MAX];
    unsigned int version;
    int signed_package;
    int installed;
    unsigned int installed_version;
    int pending;
    unsigned int pending_version;
};

struct store_system_status {
    unsigned int current_version;
    unsigned int available_version;
    int update_available;
    int pending;
    unsigned int pending_version;
};

int store_list(struct store_catalog_entry *entries, size_t cap, size_t *out_count);
int store_check(struct store_system_status *out_status);
int store_system_pending(unsigned int *out_version, char *out_path, size_t path_cap);
unsigned int store_system_version(void);
int store_install(const char *name, unsigned int *out_version, int *out_signed);
int store_update(const char *name, unsigned int *out_version, int *out_changed);
int store_apply(unsigned int *out_version);
int store_uninstall(const char *name);
int store_set_unsigned_allowed(int allowed);
int store_unsigned_allowed(void);
int store_set_unsigned_restrict(int enforced);
int store_unsigned_restrict(void);
int store_set_signed_protect(int allowed);
int store_signed_protect(void);
int store_app_command(const char *args, char *out, size_t cap, size_t *out_len);
const char *store_last_error(void);

#endif
