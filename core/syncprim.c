#include "syncprim.h"
#include "sched.h"

static uint32_t sync_owner_order[16];

static struct sync_mutex sync_mutexes[SYNC_MUTEX_CAP];
static struct sync_semaphore sync_sems[SYNC_SEM_CAP];
static struct sync_event sync_events[SYNC_EVENT_CAP];
static struct sync_barrier sync_barriers[SYNC_BARRIER_CAP];
static uint64_t sync_mutex_contend_total = 0;
static uint64_t sync_sem_wait_sum = 0;
static uint64_t sync_event_raise_sum = 0;
static uint64_t sync_barrier_release_sum = 0;

void syncprim_init(void) {
    uint32_t i;
    for (i = 0; i < SYNC_MUTEX_CAP; i++) {
        sync_mutexes[i].used = 0;
        sync_mutexes[i].held = 0;
        sync_mutexes[i].owner = 0;
        sync_mutexes[i].depth = 0;
        sync_mutexes[i].lock_order = i + 1U;
        sync_mutexes[i].waiter = 0xFFFFFFFFU;
        sync_mutexes[i].acquires = 0;
        sync_mutexes[i].contention = 0;
        sync_mutexes[i].waiters = 0;
    }
    for (i = 0; i < 16U; i++) {
        sync_owner_order[i] = 0;
    }
    for (i = 0; i < SYNC_SEM_CAP; i++) {
        sync_sems[i].used = 0;
        sync_sems[i].count = 0;
        sync_sems[i].waiters = 0;
        sync_sems[i].posts = 0;
        sync_sems[i].waits = 0;
    }
    for (i = 0; i < SYNC_EVENT_CAP; i++) {
        sync_events[i].used = 0;
        sync_events[i].signaled = 0;
        sync_events[i].raises = 0;
        sync_events[i].waits = 0;
    }
    for (i = 0; i < SYNC_BARRIER_CAP; i++) {
        sync_barriers[i].used = 0;
        sync_barriers[i].parties = 0;
        sync_barriers[i].arrived = 0;
        sync_barriers[i].releases = 0;
    }
    sync_mutex_contend_total = 0;
    sync_sem_wait_sum = 0;
    sync_event_raise_sum = 0;
    sync_barrier_release_sum = 0;
}

int sync_mutex_create(uint32_t *out_id) {
    uint32_t i;
    if (!out_id) {
        return -1;
    }
    for (i = 0; i < SYNC_MUTEX_CAP; i++) {
        if (!sync_mutexes[i].used) {
            sync_mutexes[i].used = 1;
            sync_mutexes[i].held = 0;
            sync_mutexes[i].owner = 0;
            sync_mutexes[i].depth = 0;
            sync_mutexes[i].lock_order = i + 1U;
            sync_mutexes[i].waiter = 0xFFFFFFFFU;
            if (out_id) {
                *out_id = i;
            }
            return 0;
        }
    }
    return -1;
}

int sync_mutex_acquire(uint32_t id, uint32_t owner) {
    uint32_t order;
    if (id >= SYNC_MUTEX_CAP || !sync_mutexes[id].used) {
        return -1;
    }
    order = sync_mutexes[id].lock_order;
    if (owner < 16U && sync_owner_order[owner] != 0U && order < sync_owner_order[owner]) {
        return -1;
    }
    if (sync_mutexes[id].held && sync_mutexes[id].owner == owner) {
        sync_mutexes[id].depth = sync_mutexes[id].depth + 1U;
        sync_mutexes[id].acquires = sync_mutexes[id].acquires + 1ULL;
        return 0;
    }
    if (sync_mutexes[id].held) {
        sync_mutexes[id].contention = sync_mutexes[id].contention + 1ULL;
        sync_mutexes[id].waiters = sync_mutexes[id].waiters + 1U;
        sync_mutex_contend_total = sync_mutex_contend_total + 1ULL;
        if (sync_mutexes[id].waiter == 0xFFFFFFFFU) {
            sync_mutexes[id].waiter = sched_current();
            (void)sched_block();
        }
        return -1;
    }
    sync_mutexes[id].held = 1;
    sync_mutexes[id].owner = owner;
    sync_mutexes[id].depth = 1;
    sync_mutexes[id].acquires = sync_mutexes[id].acquires + 1ULL;
    if (owner < 16U) {
        sync_owner_order[owner] = order;
    }
    return 0;
}

int sync_mutex_try(uint32_t id, uint32_t owner) {
    uint32_t order;
    if (id >= SYNC_MUTEX_CAP || !sync_mutexes[id].used) {
        return -1;
    }
    order = sync_mutexes[id].lock_order;
    if (owner < 16U && sync_owner_order[owner] != 0U && order < sync_owner_order[owner]) {
        return -1;
    }
    if (sync_mutexes[id].held && sync_mutexes[id].owner == owner) {
        sync_mutexes[id].depth = sync_mutexes[id].depth + 1U;
        sync_mutexes[id].acquires = sync_mutexes[id].acquires + 1ULL;
        return 0;
    }
    if (sync_mutexes[id].held) {
        sync_mutexes[id].contention = sync_mutexes[id].contention + 1ULL;
        sync_mutex_contend_total = sync_mutex_contend_total + 1ULL;
        return -1;
    }
    sync_mutexes[id].held = 1;
    sync_mutexes[id].owner = owner;
    sync_mutexes[id].depth = 1;
    sync_mutexes[id].acquires = sync_mutexes[id].acquires + 1ULL;
    if (owner < 16U) {
        sync_owner_order[owner] = order;
    }
    return 0;
}

int sync_mutex_release(uint32_t id, uint32_t owner) {
    if (id >= SYNC_MUTEX_CAP || !sync_mutexes[id].used ||
        !sync_mutexes[id].held || sync_mutexes[id].owner != owner) {
        return -1;
    }
    if (sync_mutexes[id].depth > 1U) {
        sync_mutexes[id].depth = sync_mutexes[id].depth - 1U;
        return 0;
    }
    sync_mutexes[id].held = 0;
    sync_mutexes[id].owner = 0;
    sync_mutexes[id].depth = 0;
    if (owner < 16U) {
        sync_owner_order[owner] = 0;
    }
    if (sync_mutexes[id].waiters > 0U) {
        sync_mutexes[id].waiters = sync_mutexes[id].waiters - 1U;
    }
    if (sync_mutexes[id].waiter != 0xFFFFFFFFU) {
        uint32_t waiter = sync_mutexes[id].waiter;
        sync_mutexes[id].waiter = 0xFFFFFFFFU;
        (void)sched_unblock(waiter);
    }
    return 0;
}

int sync_mutex_release_owner(uint32_t owner) {
    uint32_t i;
    int released = 0;
    for (i = 0; i < SYNC_MUTEX_CAP; i++) {
        if (sync_mutexes[i].used && sync_mutexes[i].held && sync_mutexes[i].owner == owner) {
            sync_mutexes[i].depth = 1;
            if (sync_mutex_release(i, owner) == 0) {
                released = 1;
            }
        }
    }
    return released ? 0 : -1;
}

int sync_sem_create(uint32_t initial, uint32_t *out_id) {
    uint32_t i;
    for (i = 0; i < SYNC_SEM_CAP; i++) {
        if (!sync_sems[i].used) {
            sync_sems[i].used = 1;
            sync_sems[i].count = initial;
            if (out_id) {
                *out_id = i;
            }
            return 0;
        }
    }
    return -1;
}

int sync_sem_post(uint32_t id) {
    if (id >= SYNC_SEM_CAP || !sync_sems[id].used) {
        return -1;
    }
    sync_sems[id].count = sync_sems[id].count + 1U;
    sync_sems[id].posts = sync_sems[id].posts + 1ULL;
    if (sync_sems[id].waiters > 0U) {
        sync_sems[id].waiters = sync_sems[id].waiters - 1U;
    }
    return 0;
}

int sync_sem_wait(uint32_t id) {
    if (id >= SYNC_SEM_CAP || !sync_sems[id].used) {
        return -1;
    }
    if (sync_sems[id].count == 0U) {
        sync_sems[id].waiters = sync_sems[id].waiters + 1U;
        sync_sem_wait_sum = sync_sem_wait_sum + 1ULL;
        return -1;
    }
    sync_sems[id].count = sync_sems[id].count - 1U;
    sync_sems[id].waits = sync_sems[id].waits + 1ULL;
    sync_sem_wait_sum = sync_sem_wait_sum + 1ULL;
    return 0;
}

int sync_event_create(uint32_t *out_id) {
    uint32_t i;
    for (i = 0; i < SYNC_EVENT_CAP; i++) {
        if (!sync_events[i].used) {
            sync_events[i].used = 1;
            sync_events[i].signaled = 0;
            if (out_id) {
                *out_id = i;
            }
            return 0;
        }
    }
    return -1;
}

int sync_event_raise(uint32_t id) {
    if (id >= SYNC_EVENT_CAP || !sync_events[id].used) {
        return -1;
    }
    sync_events[id].signaled = 1;
    sync_events[id].raises = sync_events[id].raises + 1ULL;
    sync_event_raise_sum = sync_event_raise_sum + 1ULL;
    return 0;
}

int sync_event_wait(uint32_t id) {
    if (id >= SYNC_EVENT_CAP || !sync_events[id].used) {
        return -1;
    }
    if (!sync_events[id].signaled) {
        sync_events[id].waits = sync_events[id].waits + 1ULL;
        return -1;
    }
    sync_events[id].signaled = 0;
    sync_events[id].waits = sync_events[id].waits + 1ULL;
    return 0;
}

int sync_barrier_create(uint32_t parties, uint32_t *out_id) {
    uint32_t i;
    if (parties == 0U) {
        return -1;
    }
    for (i = 0; i < SYNC_BARRIER_CAP; i++) {
        if (!sync_barriers[i].used) {
            sync_barriers[i].used = 1;
            sync_barriers[i].parties = parties;
            sync_barriers[i].arrived = 0;
            if (out_id) {
                *out_id = i;
            }
            return 0;
        }
    }
    return -1;
}

int sync_barrier_arrive(uint32_t id) {
    if (id >= SYNC_BARRIER_CAP || !sync_barriers[id].used) {
        return -1;
    }
    sync_barriers[id].arrived = sync_barriers[id].arrived + 1U;
    if (sync_barriers[id].arrived >= sync_barriers[id].parties) {
        sync_barriers[id].arrived = 0;
        sync_barriers[id].releases = sync_barriers[id].releases + 1ULL;
        sync_barrier_release_sum = sync_barrier_release_sum + 1ULL;
        return 1;
    }
    return 0;
}

uint64_t sync_mutex_contention_total(void) {
    return sync_mutex_contend_total;
}

uint64_t sync_sem_wait_total(void) {
    return sync_sem_wait_sum;
}

uint64_t sync_event_raise_total(void) {
    return sync_event_raise_sum;
}

uint64_t sync_barrier_release_total(void) {
    return sync_barrier_release_sum;
}

int syncprim_self_test(void) {
    uint32_t mid = 0;
    uint32_t sid = 0;
    uint32_t eid = 0;
    uint32_t bid = 0;
    syncprim_init();
    if (sync_mutex_create(&mid) != 0 || sync_mutex_acquire(mid, 1U) != 0 ||
        sync_mutex_release(mid, 1U) != 0) {
        return -1;
    }
    if (sync_sem_create(1U, &sid) != 0 || sync_sem_wait(sid) != 0 ||
        sync_sem_post(sid) != 0) {
        return -1;
    }
    if (sync_event_create(&eid) != 0 || sync_event_raise(eid) != 0 ||
        sync_event_wait(eid) != 0) {
        return -1;
    }
    if (sync_barrier_create(2U, &bid) != 0) {
        return -1;
    }
    if (sync_barrier_arrive(bid) != 0 || sync_barrier_arrive(bid) != 1) {
        return -1;
    }
    return 0;
}
