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
extern int unsigned_allowed;
extern char http_body[STORE_HTTP_MAX];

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

int parse_uint(const char *s, unsigned int *out);
void package_path(const char *name, char *out, size_t cap);
void sidecar_path(const char *name, const char *suffix, char *out, size_t cap);
uint32_t fnv_feed(uint32_t hash, const uint8_t *data, size_t len);
uint32_t package_signature(const char *name, const char *version, const char *payload, size_t len,
                           const char *path, const char *allow);
void format_hex8(uint32_t value, char *out);
int hex_equal(const char *a, const char *b);
int parse_server(uint8_t ip[4], uint16_t *port);
int fetch_path(const char *path, char *out, size_t cap, size_t *out_len);
int parse_catalog_line(const char *line, struct store_catalog_entry *entry);
int field_value(const char *body, size_t len, const char *key, char *out, size_t cap);
int payload_view(const char *body, size_t len, const char **out_payload, size_t *out_len);
int path_starts(const char *text, const char *prefix);
int reject_path(const char *path);
int scan_payload_paths(const char *payload, size_t len);
int check_file_list(const char *files);
int parse_archive(struct package_image *image);
int validate_image(struct package_image *image);
int download_package(const char *name, struct package_image *image);
void drop_sidecars(const char *name);
int remove_path_allowed(const char *path);
void remove_owned_files(const char *name);
unsigned int store_app_local_version(void);
int update_store_app(unsigned int *out_version, int *out_changed);
int update_one(const char *name, unsigned int *out_version, int *out_changed);
void load_allow(const char *name, char *out, size_t cap);
int begin_app(const char *name);
void end_app(void);
int deny_if_blocked(const char *path, int op);
void append_out(char *out, size_t cap, size_t *pos, const char *text);
void append_out_uint(char *out, size_t cap, size_t *pos, unsigned int value);
int read_manifest_exec(const char *name, char *out, size_t cap);
const char *next_store_token(const char *p, char *out, size_t cap);
const char *next_word(const char *p, char *out, size_t cap);
void store_emit_label(const char *s);
void store_emit_data(const char *s);
void store_emit_dec(unsigned int value);
void store_print_error(void);

#endif
