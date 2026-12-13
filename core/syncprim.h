#ifndef CORE_SYNCPRIM_H
#define CORE_SYNCPRIM_H

#include <stdint.h>

#define SYNC_MUTEX_CAP 8U
#define SYNC_SEM_CAP 8U
#define SYNC_EVENT_CAP 8U
#define SYNC_BARRIER_CAP 4U

struct sync_mutex {
    uint8_t used;
    uint8_t held;
    uint32_t owner;
    uint32_t depth;
    uint32_t lock_order;
    uint32_t waiter;
    uint64_t acquires;
    uint64_t contention;
    uint32_t waiters;
};

struct sync_semaphore {
    uint8_t used;
    uint32_t count;
    uint32_t waiters;
    uint64_t posts;
    uint64_t waits;
};

struct sync_event {
    uint8_t used;
    uint8_t signaled;
    uint64_t raises;
    uint64_t waits;
};

struct sync_barrier {
    uint8_t used;
    uint32_t parties;
    uint32_t arrived;
    uint64_t releases;
};

void syncprim_init(void);
int sync_mutex_create(uint32_t *out_id);
int sync_mutex_acquire(uint32_t id, uint32_t owner);
int sync_mutex_try(uint32_t id, uint32_t owner);
int sync_mutex_release(uint32_t id, uint32_t owner);
int sync_mutex_release_owner(uint32_t owner);
int sync_sem_create(uint32_t initial, uint32_t *out_id);
int sync_sem_post(uint32_t id);
int sync_sem_wait(uint32_t id);
int sync_event_create(uint32_t *out_id);
int sync_event_raise(uint32_t id);
int sync_event_wait(uint32_t id);
int sync_barrier_create(uint32_t parties, uint32_t *out_id);
int sync_barrier_arrive(uint32_t id);
uint64_t sync_mutex_contention_total(void);
uint64_t sync_sem_wait_total(void);
uint64_t sync_event_raise_total(void);
uint64_t sync_barrier_release_total(void);
int syncprim_self_test(void);

#endif
