#ifndef CORE_AUTH_H
#define CORE_AUTH_H

#include <stddef.h>

#define AUTH_MAX_USERS 16
#define AUTH_MAX_NAME 32
#define AUTH_MAX_PERMS 64
#define AUTH_MAX_PATH 192

typedef struct {
    char username[AUTH_MAX_NAME];
    int uid;
    int is_admin;
    int active;
} auth_user_t;

typedef struct {
    char path[AUTH_MAX_PATH];
    char owner[AUTH_MAX_NAME];
    int allow_read;
    int allow_write;
} auth_perm_entry_t;

void auth_init(void);
const char *auth_current_user(void);
int auth_current_uid(void);
int auth_is_admin(void);
int auth_switch_user(const char *username);
int auth_add_user(const char *username, int is_admin);
int auth_remove_user(const char *username);
int auth_set_owner(const char *path, const char *owner);
int auth_set_mode(const char *path, int allow_read, int allow_write);
int auth_check_file_access(const char *actor, const char *path, int is_write);
int auth_execute_command(const char *line);
int auth_is_ready(void);
void auth_begin_bypass(void);
void auth_end_bypass(void);
int auth_bypass_active(void);
int auth_guard_path(const char *path, int is_write);
void auth_note_created(const char *path);
void auth_note_removed(const char *path);

#endif
