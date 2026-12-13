#include "ipc.h"
#include "priv.h"
#include "sched.h"

static uint8_t ipc8_mail = 0;
static uint8_t ipc8_mail_full = 0;
static uint8_t ipc8_sig = 0;
static uint8_t ipc8_last_status = IPC8_STATUS_OK;
static uint8_t sync8_lock_owner = 0;
static uint8_t sync8_lock_held = 0;
static uint8_t sync8_lock_contend = 0;
static uint8_t con8_echo_mode = CON8_ECHO_ON;
static uint8_t con8_verb = CON8_VERB_NORMAL;
static uint8_t con8_line = 0;
static uint8_t ipc8_wait_id = 0xFFU;
static uint8_t sync8_wait_id = 0xFFU;

static int ipc8_priv_ok(uint8_t bank) {
    if (priv8_is_user() && !priv8_bank_allowed(bank)) {
        ipc8_last_status = IPC8_STATUS_DENIED;
        return 0;
    }
    return 1;
}

void ipc8_init(void) {
    ipc8_mail = 0;
    ipc8_mail_full = 0;
    ipc8_sig = 0;
    ipc8_last_status = IPC8_STATUS_OK;
    sync8_lock_owner = 0;
    sync8_lock_held = 0;
    sync8_lock_contend = 0;
    con8_echo_mode = CON8_ECHO_ON;
    con8_verb = CON8_VERB_NORMAL;
    con8_line = 0;
    ipc8_wait_id = 0xFFU;
    sync8_wait_id = 0xFFU;
}

uint8_t ipc8_mailbox(void) {
    return ipc8_mail;
}

uint8_t ipc8_signal(void) {
    return ipc8_sig;
}

uint8_t ipc8_status(void) {
    return ipc8_last_status;
}

int ipc8_post(uint8_t value) {
    if (!ipc8_priv_ok(0U)) {
        return -1;
    }
    if (ipc8_mail_full) {
        ipc8_last_status = IPC8_STATUS_FULL;
        return -1;
    }
    ipc8_mail = value;
    ipc8_mail_full = 1;
    ipc8_last_status = IPC8_STATUS_OK;
    return 0;
}

int ipc8_take(uint8_t *out) {
    if (!ipc8_priv_ok(0U)) {
        return -1;
    }
    if (!out) {
        ipc8_last_status = IPC8_STATUS_EMPTY;
        return -1;
    }
    if (!ipc8_mail_full) {
        ipc8_last_status = IPC8_STATUS_EMPTY;
        return -1;
    }
    *out = ipc8_mail;
    ipc8_mail_full = 0;
    ipc8_last_status = IPC8_STATUS_OK;
    return 0;
}

int ipc8_signal_raise(void) {
    if (!ipc8_priv_ok(1U)) {
        return -1;
    }
    ipc8_sig = 1;
    if (ipc8_wait_id < SCHED8_SLOT_COUNT) {
        (void)sched8_unblock(ipc8_wait_id);
        ipc8_wait_id = 0xFFU;
    }
    ipc8_last_status = IPC8_STATUS_OK;
    return 0;
}

int ipc8_wait(void) {
    if (!ipc8_priv_ok(1U)) {
        return -1;
    }
    if (ipc8_sig) {
        ipc8_last_status = IPC8_STATUS_OK;
        return 0;
    }
    ipc8_wait_id = sched8_current();
    ipc8_last_status = IPC8_STATUS_EMPTY;
    return sched8_block();
}

uint8_t ipc8_waiter(void) {
    return ipc8_wait_id;
}

int ipc8_signal_clear(void) {
    if (!ipc8_priv_ok(1U)) {
        return -1;
    }
    ipc8_sig = 0;
    ipc8_last_status = IPC8_STATUS_OK;
    return 0;
}

uint8_t sync8_owner(void) {
    return sync8_lock_owner;
}

uint8_t sync8_held(void) {
    return sync8_lock_held;
}

uint8_t sync8_contention(void) {
    return sync8_lock_contend;
}

int sync8_try_lock(uint8_t owner) {
    if (!ipc8_priv_ok(2U)) {
        return -1;
    }
    if (sync8_lock_held) {
        sync8_lock_contend = variant_add8_sat(sync8_lock_contend, 1U);
        ipc8_last_status = IPC8_STATUS_HELD;
        return -1;
    }
    sync8_lock_held = SYNC8_HELD;
    sync8_lock_owner = owner;
    ipc8_last_status = IPC8_STATUS_OK;
    return 0;
}

int sync8_unlock(uint8_t owner) {
    if (!ipc8_priv_ok(2U)) {
        return -1;
    }
    if (!sync8_lock_held || sync8_lock_owner != owner) {
        ipc8_last_status = IPC8_STATUS_DENIED;
        return -1;
    }
    sync8_lock_held = SYNC8_FREE;
    sync8_lock_owner = 0;
    if (sync8_wait_id < SCHED8_SLOT_COUNT) {
        uint8_t waiter = sync8_wait_id;
        sync8_wait_id = 0xFFU;
        (void)sched8_unblock(waiter);
    }
    ipc8_last_status = IPC8_STATUS_OK;
    return 0;
}

int sync8_wait_lock(uint8_t owner) {
    if (sync8_try_lock(owner) == 0) {
        return 0;
    }
    if (sync8_wait_id < SCHED8_SLOT_COUNT) {
        ipc8_last_status = IPC8_STATUS_HELD;
        return -1;
    }
    sync8_wait_id = sched8_current();
    return sched8_block();
}

uint8_t sync8_waiter(void) {
    return sync8_wait_id;
}

uint8_t con8_echo(void) {
    return con8_echo_mode;
}

uint8_t con8_verbosity(void) {
    return con8_verb;
}

uint8_t con8_line_len(void) {
    return con8_line;
}

int con8_set_echo(uint8_t on) {
    if (!ipc8_priv_ok(3U)) {
        return -1;
    }
    con8_echo_mode = on ? CON8_ECHO_ON : CON8_ECHO_OFF;
    ipc8_last_status = IPC8_STATUS_OK;
    return 0;
}

int con8_set_verbosity(uint8_t level) {
    if (!ipc8_priv_ok(3U)) {
        return -1;
    }
    if (level > CON8_VERB_LOUD) {
        ipc8_last_status = IPC8_STATUS_DENIED;
        return -1;
    }
    con8_verb = level;
    ipc8_last_status = IPC8_STATUS_OK;
    return 0;
}

int con8_put(uint8_t ch) {
    if (!ipc8_priv_ok(3U)) {
        return -1;
    }
    if (ch == '\n' || ch == '\r') {
        con8_line = 0;
    } else if (con8_line < CON8_LINE_CAP) {
        con8_line = (uint8_t)(con8_line + 1U);
    }
    ipc8_last_status = IPC8_STATUS_OK;
    return 0;
}

int ipc8_self_test(void) {
    uint8_t value = 0;
    ipc8_init();
    if (ipc8_post(0xA5U) != 0 || ipc8_take(&value) != 0 || value != 0xA5U) {
        return -1;
    }
    if (ipc8_signal_raise() != 0 || ipc8_signal() != 1U) {
        return -1;
    }
    if (sync8_try_lock(1U) != 0 || sync8_try_lock(2U) == 0) {
        return -1;
    }
    if (sync8_unlock(1U) != 0 || sync8_held() != 0U) {
        return -1;
    }
    if (con8_set_echo(CON8_ECHO_ON) != 0 || con8_put('a') != 0 || con8_line_len() != 1U) {
        return -1;
    }
    return 0;
}
