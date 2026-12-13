#include "ipc.h"
#include "priv.h"
#include "interrupt.h"
#include "sched.h"

#define SYNC16_ORDER_NONE 0U
#define SYNC16_ORDER_MUTEX 1U
#define SYNC16_ORDER_SEM 2U

static struct ipc16_slot ipc16_slots[IPC16_SLOT_CAP];
static uint16_t ipc16_used = 0;
static uint16_t ipc16_last_status = IPC16_STATUS_OK;
static uint16_t sync16_m_held = 0;
static uint16_t sync16_m_owner = 0;
static uint16_t sync16_m_contend = 0;
static uint16_t sync16_s_count = 1;
static uint16_t sync16_s_waiters = 0;
static uint16_t tty16_cur_mode = TTY16_MODE_COOKED;
static uint16_t tty16_cur_echo = TTY16_ECHO_ON;
static uint16_t tty16_cur_cols = 80;
static uint16_t sync16_order[SCHED16_TASK_COUNT];
static uint8_t sync16_mutex_waiter = 0xFFU;
static uint8_t sync16_sem_waiter = 0xFFU;

void ipc16_init(void) {
    uint16_t i;
    uint16_t j;
    for (i = 0; i < IPC16_SLOT_CAP; i++) {
        ipc16_slots[i].sender = 0;
        ipc16_slots[i].receiver = 0;
        ipc16_slots[i].code = 0;
        ipc16_slots[i].length = 0;
        ipc16_slots[i].used = 0;
        for (j = 0; j < IPC16_PAYLOAD_MAX; j++) {
            ipc16_slots[i].data[j] = 0;
        }
    }
    ipc16_used = 0;
    ipc16_last_status = IPC16_STATUS_OK;
    sync16_m_held = 0;
    sync16_m_owner = 0;
    sync16_m_contend = 0;
    sync16_s_count = 1;
    sync16_s_waiters = 0;
    tty16_cur_mode = TTY16_MODE_COOKED;
    tty16_cur_echo = TTY16_ECHO_ON;
    tty16_cur_cols = 80;
    for (i = 0; i < SCHED16_TASK_COUNT; i++) {
        sync16_order[i] = SYNC16_ORDER_NONE;
    }
    sync16_mutex_waiter = 0xFFU;
    sync16_sem_waiter = 0xFFU;
}

uint16_t ipc16_depth(void) {
    return IPC16_SLOT_CAP;
}

uint16_t ipc16_count(void) {
    return ipc16_used;
}

uint16_t ipc16_status(void) {
    return ipc16_last_status;
}

int ipc16_range_ok(uint16_t segment, uint16_t offset, uint16_t length) {
    uint32_t linear;
    uint32_t end;
    if (length == 0U || length > IPC16_PAYLOAD_MAX) {
        return 0;
    }
    if (!variant_segment_fits(segment, offset)) {
        return 0;
    }
    linear = ((uint32_t)segment << 4) + (uint32_t)offset;
    end = linear + (uint32_t)length;
    if (linear > IPC16_ADDR_LIMIT || end < linear || end - 1U > IPC16_ADDR_LIMIT) {
        return 0;
    }
    if (!interrupt16_linear_ok(linear) || !interrupt16_linear_ok(end - 1U)) {
        return 0;
    }
    return 1;
}

int ipc16_send(uint16_t sender, uint16_t receiver, uint16_t code, uint16_t length) {
    uint16_t i;
    uint16_t j;
    if (priv16_is_user()) {
        ipc16_last_status = IPC16_STATUS_DENIED;
        return -1;
    }
    if (!ipc16_range_ok(0x1000U, 0x0000U, length == 0U ? 1U : length)) {
        ipc16_last_status = IPC16_STATUS_RANGE;
        return -1;
    }
    if (ipc16_used >= IPC16_SLOT_CAP || length > IPC16_PAYLOAD_MAX) {
        ipc16_last_status = IPC16_STATUS_FULL;
        return -1;
    }
    for (i = 0; i < IPC16_SLOT_CAP; i++) {
        if (!ipc16_slots[i].used) {
            ipc16_slots[i].used = 1;
            ipc16_slots[i].sender = sender;
            ipc16_slots[i].receiver = receiver;
            ipc16_slots[i].code = code;
            ipc16_slots[i].length = length;
            for (j = 0; j < length; j++) {
                ipc16_slots[i].data[j] = (uint8_t)(0x10U + j);
            }
            ipc16_used = (uint16_t)(ipc16_used + 1U);
            ipc16_last_status = IPC16_STATUS_OK;
            return 0;
        }
    }
    ipc16_last_status = IPC16_STATUS_FULL;
    return -1;
}

int ipc16_recv(uint16_t receiver, struct ipc16_slot *out) {
    uint16_t i;
    if (priv16_is_user()) {
        ipc16_last_status = IPC16_STATUS_DENIED;
        return -1;
    }
    for (i = 0; i < IPC16_SLOT_CAP; i++) {
        if (ipc16_slots[i].used && ipc16_slots[i].receiver == receiver) {
            if (out) {
                *out = ipc16_slots[i];
            }
            ipc16_slots[i].used = 0;
            if (ipc16_used > 0U) {
                ipc16_used = (uint16_t)(ipc16_used - 1U);
            }
            ipc16_last_status = IPC16_STATUS_OK;
            return 0;
        }
    }
    ipc16_last_status = IPC16_STATUS_EMPTY;
    return -1;
}

uint16_t sync16_mutex_held(void) {
    return sync16_m_held;
}

uint16_t sync16_mutex_owner(void) {
    return sync16_m_owner;
}

uint16_t sync16_mutex_contention(void) {
    return sync16_m_contend;
}

uint16_t sync16_sem_count(void) {
    return sync16_s_count;
}

uint16_t sync16_sem_waiters(void) {
    return sync16_s_waiters;
}

int sync16_mutex_acquire(uint16_t owner) {
    if (priv16_is_user()) {
        ipc16_last_status = IPC16_STATUS_DENIED;
        return -1;
    }
    if (owner < SCHED16_TASK_COUNT && sync16_order[owner] >= SYNC16_ORDER_SEM) {
        ipc16_last_status = IPC16_STATUS_DENIED;
        return -1;
    }
    if (sync16_m_held) {
        sync16_m_contend = (uint16_t)(sync16_m_contend + 1U);
        if (sync16_mutex_waiter == 0xFFU) {
            sync16_mutex_waiter = sched16_current();
            (void)sched16_block();
        }
        ipc16_last_status = IPC16_STATUS_FULL;
        return -1;
    }
    sync16_m_held = SYNC16_HELD;
    sync16_m_owner = owner;
    if (owner < SCHED16_TASK_COUNT) {
        sync16_order[owner] = SYNC16_ORDER_MUTEX;
    }
    ipc16_last_status = IPC16_STATUS_OK;
    return 0;
}

int sync16_mutex_release(uint16_t owner) {
    if (!sync16_m_held || sync16_m_owner != owner) {
        ipc16_last_status = IPC16_STATUS_DENIED;
        return -1;
    }
    if (priv16_is_user()) {
        ipc16_last_status = IPC16_STATUS_DENIED;
        return -1;
    }
    sync16_m_held = SYNC16_FREE;
    sync16_m_owner = 0;
    if (owner < SCHED16_TASK_COUNT) {
        sync16_order[owner] = SYNC16_ORDER_NONE;
    }
    if (sync16_mutex_waiter < SCHED16_TASK_COUNT) {
        uint8_t waiter = sync16_mutex_waiter;
        sync16_mutex_waiter = 0xFFU;
        (void)sched16_unblock(waiter);
    }
    ipc16_last_status = IPC16_STATUS_OK;
    return 0;
}

int sync16_sem_post(void) {
    if (priv16_is_user()) {
        ipc16_last_status = IPC16_STATUS_DENIED;
        return -1;
    }
    sync16_s_count = (uint16_t)(sync16_s_count + 1U);
    if (sync16_s_waiters > 0U) {
        sync16_s_waiters = (uint16_t)(sync16_s_waiters - 1U);
    }
    if (sync16_sem_waiter < SCHED16_TASK_COUNT) {
        uint8_t waiter = sync16_sem_waiter;
        sync16_sem_waiter = 0xFFU;
        (void)sched16_unblock(waiter);
    }
    ipc16_last_status = IPC16_STATUS_OK;
    return 0;
}

int sync16_sem_wait(void) {
    uint8_t owner = sched16_current();
    if (priv16_is_user()) {
        ipc16_last_status = IPC16_STATUS_DENIED;
        return -1;
    }
    if (owner < SCHED16_TASK_COUNT && sync16_order[owner] > SYNC16_ORDER_SEM) {
        ipc16_last_status = IPC16_STATUS_DENIED;
        return -1;
    }
    if (sync16_s_count == 0U) {
        sync16_s_waiters = (uint16_t)(sync16_s_waiters + 1U);
        if (sync16_sem_waiter == 0xFFU) {
            sync16_sem_waiter = owner;
            (void)sched16_block();
        }
        ipc16_last_status = IPC16_STATUS_EMPTY;
        return -1;
    }
    sync16_s_count = (uint16_t)(sync16_s_count - 1U);
    if (owner < SCHED16_TASK_COUNT && sync16_order[owner] < SYNC16_ORDER_SEM) {
        sync16_order[owner] = SYNC16_ORDER_SEM;
    }
    ipc16_last_status = IPC16_STATUS_OK;
    return 0;
}

uint16_t tty16_mode(void) {
    return tty16_cur_mode;
}

uint16_t tty16_echo(void) {
    return tty16_cur_echo;
}

uint16_t tty16_cols(void) {
    return tty16_cur_cols;
}

int tty16_set_mode(uint16_t mode) {
    if (priv16_is_user()) {
        ipc16_last_status = IPC16_STATUS_DENIED;
        return -1;
    }
    if (mode != TTY16_MODE_RAW && mode != TTY16_MODE_COOKED) {
        ipc16_last_status = IPC16_STATUS_RANGE;
        return -1;
    }
    tty16_cur_mode = mode;
    ipc16_last_status = IPC16_STATUS_OK;
    return 0;
}

int tty16_set_echo(uint16_t on) {
    if (priv16_is_user()) {
        ipc16_last_status = IPC16_STATUS_DENIED;
        return -1;
    }
    tty16_cur_echo = on ? TTY16_ECHO_ON : TTY16_ECHO_OFF;
    ipc16_last_status = IPC16_STATUS_OK;
    return 0;
}

int tty16_set_cols(uint16_t cols) {
    if (priv16_is_user() || cols == 0U || cols > 132U) {
        ipc16_last_status = IPC16_STATUS_RANGE;
        return -1;
    }
    tty16_cur_cols = cols;
    ipc16_last_status = IPC16_STATUS_OK;
    return 0;
}

int ipc16_self_test(void) {
    struct ipc16_slot slot;
    ipc16_init();
    if (!ipc16_range_ok(0x1000U, 0x0000U, 8U)) {
        return -1;
    }
    if (ipc16_range_ok(0xFFFFU, 0xFFF0U, 32U)) {
        return -1;
    }
    if (ipc16_send(1U, 2U, 7U, 4U) != 0 || ipc16_recv(2U, &slot) != 0) {
        return -1;
    }
    if (slot.code != 7U || slot.length != 4U) {
        return -1;
    }
    if (sync16_mutex_acquire(3U) != 0 || sync16_mutex_release(3U) != 0) {
        return -1;
    }
    if (sync16_sem_wait() != 0 || sync16_sem_post() != 0) {
        return -1;
    }
    if (tty16_set_mode(TTY16_MODE_RAW) != 0 || tty16_mode() != TTY16_MODE_RAW) {
        return -1;
    }
    return 0;
}
