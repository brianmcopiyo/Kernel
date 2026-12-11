#ifndef CORE_AUTH_DB_H
#define CORE_AUTH_DB_H

#include "../auth.h"
#include "../smp.h"

extern spinlock_t auth_lock;
extern auth_user_t user_table[AUTH_MAX_USERS];
extern int user_count;
extern int current_index;
extern int next_uid;
extern auth_perm_entry_t perm_table[AUTH_MAX_PERMS];
extern int perm_count;
extern int auth_ready_flag;
extern int bypass_depth;
extern char users_buffer[1024];
extern char perms_buffer[4096];

size_t auth_text_length(const char *s);
int auth_text_equal(const char *a, const char *b);
int auth_text_starts(const char *s, const char *prefix);
void auth_text_copy(char *dst, size_t cap, const char *src);
void auth_text_append(char *dst, size_t cap, const char *src);
char auth_ascii_lower(char c);
int auth_name_valid(const char *name);
void auth_lower_copy(char *dst, size_t cap, const char *src);
int auth_find_user_index(const char *name);
void auth_normalize_perm_path(const char *path, char *out, size_t cap);
auth_perm_entry_t *auth_find_perm(const char *norm_path);
auth_perm_entry_t *auth_find_or_add_perm(const char *norm_path, int create);
int auth_database_path(const char *norm);
void auth_emit_amber(const char *s);
void auth_emit_green(const char *s);
void auth_emit_green_int(int v);
void auth_emit_newline(void);
void auth_save_users_db(void);
void auth_save_perms_db(void);
void auth_load_users_db(void);
void auth_load_perms_db(void);
void auth_ensure_builtin_users(void);
int auth_command_execute(const char *line);

#endif
