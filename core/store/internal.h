#ifndef CORE_STORE_INTERNAL_H
#define CORE_STORE_INTERNAL_H

#include "../store.h"
#include "../smp.h"
#include "../../fs/vfs.h"
#include <stdint.h>

#define STORE_REGISTRY_PATH "/packages.db"
#define STORE_HTTP_MAX 4096U
#define STORE_ARCHIVE_MAX 8U

struct installed_package {
    char name[STORE_NAME_MAX];
    unsigned int version;
    int signed_package;
};

struct archive_entry {
    char path[VFS_PATH_MAX];
    char content[128];
    size_t content_len;
    int is_dir;
};

struct package_image {
    char payload[STORE_PAYLOAD_MAX];
    size_t payload_len;
    unsigned int version;
    int signed_package;
    char path[VFS_PATH_MAX];
    char allow[96];
    char files[128];
    struct archive_entry entries[STORE_ARCHIVE_MAX];
    size_t entry_count;
    int archive;
};

extern spinlock_t store_lock;
extern struct installed_package installed_table[STORE_CATALOG_MAX];
extern size_t installed_count;
extern int session_active;
extern char last_error[80];

void set_error(const char *text);
size_t text_len(const char *s);
int text_equal(const char *a, const char *b);
void copy_text(char *dst, const char *src, size_t cap);
int name_ok(const char *name);
void append_text(char *dst, size_t cap, size_t *pos, const char *src);
void append_uint(char *dst, size_t cap, size_t *pos, unsigned int value);
int ensure_parents(const char *path);
int extract_image(const char *name, const struct package_image *image);
void rollback_image(const char *name, const struct package_image *image);
int download_package_ex(const char *name, struct package_image *image, int system_package);

uint32_t checksum_bytes(const char *data, size_t len);
int checksum_valid(const char *data, size_t len);
int persist_registry_file(const char *path, const char *data, size_t len);
int load_registry(void);
int save_registry(void);
int find_installed(const char *name);
void app_dir_path(const char *name, char *out, size_t cap);
int ensure_app_dir(const char *dir);
void ensure_store_app_dir(void);
int write_app_dir(const char *name, const struct package_image *image);
void remove_app_dir(const char *name);
int app_path_ok(const char *name, const char *path);
int load_app_registry(void);
int save_app_registry(void);
int write_installed(const char *name, const struct package_image *image, int replace);

int payload_is_elf(const char *payload, size_t len);
int text_contains(const char *hay, const char *needle);
int verify_boot_image(void);
int verify_pending_state(void);
int place_boot_image(void);
int stage_system(const struct package_image *image);
int store_apply_staged(unsigned int *out_version);
int update_system(unsigned int *out_version, int *out_changed);
int store_stage_reject_install(const char *name);
int store_stage_reject_uninstall(const char *name);
const char *store_stage_session_user(void);

#endif
