#include "store.h"
#include <stdint.h>
#include "../fs/vfs.h"
#include "../net/net.h"
#include "../drivers/console/console.h"
#include "shell.h"
#include "auth.h"
#include "smp.h"
#include "store/internal.h"

spinlock_t store_lock;
struct installed_package installed_table[STORE_CATALOG_MAX];
size_t installed_count = 0;
int unsigned_allowed = 1;
int session_active = 0;
char last_error[80];
char http_body[STORE_HTTP_MAX];

void store_init(void) {
    spinlock_init(&store_lock);
    spinlock_acquire(&store_lock);
    session_active = 0;
    unsigned_allowed = 1;
    last_error[0] = '\0';
    vfs_set_unsigned_restrict(1);
    vfs_set_signed_protect(0);
    vfs_set_restricted(0);
    vfs_set_app_policy(0, "");
    if (vfs_is_mounted()) {
        auth_begin_bypass();
        ensure_store_app_dir();
        (void)load_app_registry();
        (void)save_app_registry();
        auth_end_bypass();
    }
    spinlock_release(&store_lock);
}
