#ifndef CORE_SMP_LOCK_H
#define CORE_SMP_LOCK_H

#include "../smp.h"

uint32_t smp_lock_next_token(void);
uint32_t smp_lock_current_owner(void);
void smp_lock_acquire_ordered(spinlock_t *table_lock, spinlock_t *cpu_lock);
void smp_lock_release_ordered(spinlock_t *cpu_lock, spinlock_t *table_lock);

#endif
