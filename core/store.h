#ifndef CORE_STORE_H
#define CORE_STORE_H

#include <stddef.h>

#define STORE_NAME_MAX 20U
#define STORE_VERSION_MAX 12U
#define STORE_CATALOG_MAX 8U
#define STORE_PAYLOAD_MAX 2048U

struct store_catalog_entry {
    char name[STORE_NAME_MAX];
    unsigned int version;
    int signed_package;
    int installed;
    unsigned int installed_version;
};

int store_list(struct store_catalog_entry *entries, size_t cap, size_t *out_count);
int store_install(const char *name, unsigned int *out_version, int *out_signed);
int store_update(const char *name, unsigned int *out_version, int *out_changed);
int store_remove(const char *name);
int store_set_unsigned_allowed(int allowed);
int store_unsigned_allowed(void);
const char *store_last_error(void);

#endif
