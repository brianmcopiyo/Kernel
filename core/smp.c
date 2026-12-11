#include "smp.h"
#include "smp/dispatch.h"
#include "smp/lock.h"

void smp_init(void) {
    smp_dispatch_init();
}

uint32_t smp_cpu_count(void) {
    uint32_t n;
    spinlock_acquire(&smp_table_lock);
    n = smp_core_count;
    spinlock_release(&smp_table_lock);
    return n;
}

uint32_t smp_current_cpu(void) {
    uint32_t id;
    spinlock_acquire(&smp_table_lock);
    id = smp_selected_cpu;
    spinlock_release(&smp_table_lock);
    return id;
}

int smp_dispatch_active(void) {
    return __atomic_load_n(&smp_dispatch_flag, __ATOMIC_ACQUIRE) != 0;
}

uint32_t smp_executing_cpu(void) {
    return __atomic_load_n(&smp_executing_cpu_id, __ATOMIC_ACQUIRE);
}

const cpu_core_t *smp_get_core(uint32_t idx) {
    const cpu_core_t *core;
    spinlock_acquire(&smp_table_lock);
    core = (idx < smp_core_count) ? &smp_core_table[idx] : 0;
    spinlock_release(&smp_table_lock);
    return core;
}
