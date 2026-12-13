#include "ipc.h"
#include "priv.h"
#include "sched.h"

static struct ipc32_message ipc32_ring[IPC32_RING_CAP];
static struct drv32_slot drv32_table[DRV32_SLOT_CAP];
static uint32_t ipc32_head = 0;
static uint32_t ipc32_used = 0;
static uint32_t ipc32_seq = 1;
static uint32_t ipc32_last_status = IPC32_STATUS_OK;
static uint32_t sync32_m_held = 0;
static uint32_t sync32_m_owner = 0;
static uint32_t sync32_m_contend = 0;
static uint32_t sync32_m_waiters = 0;
static uint32_t sync32_s_count = 1;
static uint32_t sync32_s_waiters = 0;
static uint32_t drv32_used = 0;
static uint8_t sync32_mutex_waiter = 0xFFU;

static int ipc32_priv_ok(void) {
    if (priv32_is_user()) {
        ipc32_last_status = IPC32_STATUS_DENIED;
        return 0;
    }
    return 1;
}

static int ipc32_name_eq(const char *a, const char *b) {
    uint32_t i = 0;
    if (!a || !b) {
        return 0;
    }
    while (a[i] && b[i] && i < DRV32_NAME_LEN) {
        if (a[i] != b[i]) {
            return 0;
        }
        i++;
    }
    return a[i] == b[i];
}

static void ipc32_name_copy(char *dst, const char *src) {
    uint32_t i = 0;
    if (!dst) {
        return;
    }
    if (!src) {
        dst[0] = '\0';
        return;
    }
    while (src[i] && i + 1U < DRV32_NAME_LEN) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

void ipc32_init(void) {
    uint32_t i;
    uint32_t j;
    for (i = 0; i < IPC32_RING_CAP; i++) {
        ipc32_ring[i].sequence = 0;
        ipc32_ring[i].producer = 0;
        ipc32_ring[i].consumer = 0;
        ipc32_ring[i].tag = 0;
        ipc32_ring[i].used = 0;
    }
    for (i = 0; i < DRV32_SLOT_CAP; i++) {
        drv32_table[i].used = 0;
        drv32_table[i].kind = 0;
        drv32_table[i].major = 0;
        drv32_table[i].minor = 0;
        drv32_table[i].opens = 0;
        for (j = 0; j < DRV32_NAME_LEN; j++) {
            drv32_table[i].name[j] = '\0';
        }
    }
    ipc32_head = 0;
    ipc32_used = 0;
    ipc32_seq = 1;
    ipc32_last_status = IPC32_STATUS_OK;
    sync32_m_held = 0;
    sync32_m_owner = 0;
    sync32_m_contend = 0;
    sync32_m_waiters = 0;
    sync32_s_count = 1;
    sync32_s_waiters = 0;
    drv32_used = 0;
    sync32_mutex_waiter = 0xFFU;
}

uint32_t ipc32_depth(void) {
    return IPC32_RING_CAP;
}

uint32_t ipc32_count(void) {
    return ipc32_used;
}

uint32_t ipc32_sequence(void) {
    return ipc32_seq;
}

uint32_t ipc32_status(void) {
    return ipc32_last_status;
}

int ipc32_post(uint32_t producer, uint32_t consumer, uint32_t tag) {
    uint32_t index;
    if (!ipc32_priv_ok()) {
        return -1;
    }
    if (ipc32_used >= IPC32_RING_CAP) {
        ipc32_last_status = IPC32_STATUS_FULL;
        return -1;
    }
    index = (ipc32_head + ipc32_used) % IPC32_RING_CAP;
    if (ipc32_ring[index].used) {
        ipc32_last_status = IPC32_STATUS_FULL;
        return -1;
    }
    ipc32_ring[index].used = 1;
    ipc32_ring[index].sequence = ipc32_seq;
    ipc32_ring[index].producer = producer;
    ipc32_ring[index].consumer = consumer;
    ipc32_ring[index].tag = tag;
    ipc32_seq = ipc32_seq + 1U;
    ipc32_used = ipc32_used + 1U;
    ipc32_last_status = IPC32_STATUS_OK;
    return 0;
}

int ipc32_take(uint32_t consumer, struct ipc32_message *out) {
    uint32_t i;
    if (!ipc32_priv_ok()) {
        return -1;
    }
    for (i = 0; i < ipc32_used; i++) {
        uint32_t index = (ipc32_head + i) % IPC32_RING_CAP;
        if (ipc32_ring[index].used && ipc32_ring[index].consumer == consumer) {
            if (out) {
                *out = ipc32_ring[index];
            }
            ipc32_ring[index].used = 0;
            if (i == 0U) {
                ipc32_head = (ipc32_head + 1U) % IPC32_RING_CAP;
            }
            ipc32_used = ipc32_used - 1U;
            ipc32_last_status = IPC32_STATUS_OK;
            return 0;
        }
    }
    ipc32_last_status = IPC32_STATUS_EMPTY;
    return -1;
}

uint32_t sync32_mutex_held(void) {
    return sync32_m_held;
}

uint32_t sync32_mutex_owner(void) {
    return sync32_m_owner;
}

uint32_t sync32_mutex_contention(void) {
    return sync32_m_contend;
}

uint32_t sync32_mutex_waiters(void) {
    return sync32_m_waiters;
}

uint32_t sync32_sem_count(void) {
    return sync32_s_count;
}

uint32_t sync32_sem_waiters(void) {
    return sync32_s_waiters;
}

int sync32_mutex_acquire(uint32_t owner) {
    if (!ipc32_priv_ok()) {
        return -1;
    }
    if (sync32_m_held) {
        sync32_m_contend = sync32_m_contend + 1U;
        sync32_m_waiters = sync32_m_waiters + 1U;
        if (sync32_mutex_waiter == 0xFFU) {
            sync32_mutex_waiter = sched32_current();
            (void)sched32_block();
        }
        ipc32_last_status = IPC32_STATUS_FULL;
        return -1;
    }
    sync32_m_held = SYNC32_HELD;
    sync32_m_owner = owner;
    ipc32_last_status = IPC32_STATUS_OK;
    return 0;
}

int sync32_mutex_try(uint32_t owner) {
    if (!ipc32_priv_ok()) {
        return -1;
    }
    if (sync32_m_held) {
        sync32_m_contend = sync32_m_contend + 1U;
        ipc32_last_status = IPC32_STATUS_FULL;
        return -1;
    }
    sync32_m_held = SYNC32_HELD;
    sync32_m_owner = owner;
    ipc32_last_status = IPC32_STATUS_OK;
    return 0;
}

int sync32_mutex_release(uint32_t owner) {
    if (!ipc32_priv_ok() || !sync32_m_held || sync32_m_owner != owner) {
        ipc32_last_status = IPC32_STATUS_DENIED;
        return -1;
    }
    sync32_m_held = SYNC32_FREE;
    sync32_m_owner = 0;
    if (sync32_m_waiters > 0U) {
        sync32_m_waiters = sync32_m_waiters - 1U;
    }
    if (sync32_mutex_waiter < SCHED32_TASK_COUNT) {
        uint8_t waiter = sync32_mutex_waiter;
        sync32_mutex_waiter = 0xFFU;
        (void)sched32_unblock(waiter);
    }
    ipc32_last_status = IPC32_STATUS_OK;
    return 0;
}

int sync32_orphan_release(uint32_t owner) {
    if (!sync32_m_held || sync32_m_owner != owner) {
        return -1;
    }
    sync32_m_held = SYNC32_FREE;
    sync32_m_owner = 0;
    if (sync32_m_waiters > 0U) {
        sync32_m_waiters = sync32_m_waiters - 1U;
    }
    if (sync32_mutex_waiter < SCHED32_TASK_COUNT) {
        uint8_t waiter = sync32_mutex_waiter;
        sync32_mutex_waiter = 0xFFU;
        (void)sched32_unblock(waiter);
    }
    return 0;
}

int sync32_sem_post(void) {
    if (!ipc32_priv_ok()) {
        return -1;
    }
    sync32_s_count = sync32_s_count + 1U;
    if (sync32_s_waiters > 0U) {
        sync32_s_waiters = sync32_s_waiters - 1U;
    }
    ipc32_last_status = IPC32_STATUS_OK;
    return 0;
}

int sync32_sem_wait(void) {
    if (!ipc32_priv_ok()) {
        return -1;
    }
    if (sync32_s_count == 0U) {
        sync32_s_waiters = sync32_s_waiters + 1U;
        ipc32_last_status = IPC32_STATUS_EMPTY;
        return -1;
    }
    sync32_s_count = sync32_s_count - 1U;
    ipc32_last_status = IPC32_STATUS_OK;
    return 0;
}

uint32_t drv32_count(void) {
    return drv32_used;
}

int drv32_register(const char *name, uint8_t kind, uint32_t major, uint32_t minor) {
    uint32_t i;
    if (!ipc32_priv_ok() || !name || !name[0]) {
        ipc32_last_status = IPC32_STATUS_DENIED;
        return -1;
    }
    for (i = 0; i < DRV32_SLOT_CAP; i++) {
        if (drv32_table[i].used && ipc32_name_eq(drv32_table[i].name, name)) {
            ipc32_last_status = IPC32_STATUS_FULL;
            return -1;
        }
    }
    for (i = 0; i < DRV32_SLOT_CAP; i++) {
        if (!drv32_table[i].used) {
            drv32_table[i].used = 1;
            ipc32_name_copy(drv32_table[i].name, name);
            drv32_table[i].kind = kind;
            drv32_table[i].major = major;
            drv32_table[i].minor = minor;
            drv32_table[i].opens = 0;
            drv32_used = drv32_used + 1U;
            ipc32_last_status = IPC32_STATUS_OK;
            return (int)i;
        }
    }
    ipc32_last_status = IPC32_STATUS_FULL;
    return -1;
}

int drv32_open(const char *name) {
    uint32_t i;
    if (!ipc32_priv_ok() || !name) {
        ipc32_last_status = IPC32_STATUS_DENIED;
        return -1;
    }
    for (i = 0; i < DRV32_SLOT_CAP; i++) {
        if (drv32_table[i].used && ipc32_name_eq(drv32_table[i].name, name)) {
            drv32_table[i].opens = drv32_table[i].opens + 1U;
            ipc32_last_status = IPC32_STATUS_OK;
            return (int)i;
        }
    }
    ipc32_last_status = IPC32_STATUS_EMPTY;
    return -1;
}

const struct drv32_slot *drv32_get(uint32_t index) {
    if (index >= DRV32_SLOT_CAP) {
        return 0;
    }
    return &drv32_table[index];
}

int ipc32_self_test(void) {
    struct ipc32_message msg;
    int drv;
    ipc32_init();
    if (ipc32_post(1U, 2U, 0xABCDu) != 0 || ipc32_take(2U, &msg) != 0) {
        return -1;
    }
    if (msg.tag != 0xABCDu) {
        return -1;
    }
    if (sync32_mutex_try(5U) != 0 || sync32_mutex_release(5U) != 0) {
        return -1;
    }
    if (sync32_sem_wait() != 0 || sync32_sem_post() != 0) {
        return -1;
    }
    drv = drv32_register("tty", 1U, 4U, 0U);
    if (drv < 0 || drv32_open("tty") < 0 || drv32_count() != 1U) {
        return -1;
    }
    return 0;
}
