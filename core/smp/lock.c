#include "lock.h"

static volatile uint32_t lock_sequence = 1;

uint32_t smp_lock_next_token(void) {
    uint32_t token = __atomic_fetch_add(&lock_sequence, 1U, __ATOMIC_RELAXED);
    return token == 0U ? 1U : token;
}

void spinlock_init(spinlock_t *lock) {
    if (lock == 0) {
        return;
    }
    lock->locked = 0;
    lock->owner = 0;
    lock->depth = 0;
}

void spinlock_acquire(spinlock_t *lock) {
    uint32_t me;
    if (lock == 0) {
        return;
    }
    me = smp_lock_current_owner();
    if (me == 0U) {
        me = smp_lock_next_token();
    }
    if (lock->locked != 0U && lock->owner == me && lock->depth > 0U) {
        lock->depth++;
        return;
    }
    while (__atomic_test_and_set(&lock->locked, __ATOMIC_ACQUIRE)) {
        if (lock->owner == me && lock->depth > 0U) {
            lock->depth++;
            return;
        }
        __asm__ volatile ("pause");
    }
    lock->owner = me;
    lock->depth = 1;
}

void spinlock_release(spinlock_t *lock) {
    if (lock == 0 || lock->locked == 0U) {
        return;
    }
    if (lock->depth > 1U) {
        lock->depth--;
        return;
    }
    lock->depth = 0;
    lock->owner = 0;
    __atomic_clear(&lock->locked, __ATOMIC_RELEASE);
}

void smp_lock_acquire_ordered(spinlock_t *table_lock, spinlock_t *cpu_lock) {
    spinlock_acquire(table_lock);
    if (cpu_lock != 0) {
        spinlock_acquire(cpu_lock);
    }
}

void smp_lock_release_ordered(spinlock_t *cpu_lock, spinlock_t *table_lock) {
    if (cpu_lock != 0) {
        spinlock_release(cpu_lock);
    }
    spinlock_release(table_lock);
}
