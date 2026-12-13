#include "auth.h"
#include "auth/db.h"
#include "shell.h"
#include "store.h"
#include "../fs/vfs.h"

spinlock_t auth_lock;
auth_user_t user_table[AUTH_MAX_USERS];
int user_count = 0;
int current_index = 0;
int next_uid = 1001;
auth_perm_entry_t perm_table[AUTH_MAX_PERMS];
int perm_count = 0;
int auth_ready_flag = 0;
int bypass_depth = 0;
char users_buffer[1024];
char perms_buffer[4096];

int auth_execute_command(const char *line) {
    return auth_command_execute(line);
}
