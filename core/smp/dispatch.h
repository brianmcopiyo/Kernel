#ifndef CORE_SMP_DISPATCH_H
#define CORE_SMP_DISPATCH_H

#include "../smp.h"

struct limine_mp_info;

extern spinlock_t smp_table_lock;
extern spinlock_t smp_cpu_locks[SMP_MAX_CPUS];
extern cpu_core_t smp_core_table[SMP_MAX_CPUS];
extern uint32_t smp_core_count;
extern uint32_t smp_selected_cpu;
extern volatile uint32_t smp_executing_cpu_id;
extern volatile int smp_dispatch_flag;
extern volatile int smp_dispatch_depth;

void smp_text_copy(char *dst, size_t cap, const char *src);
int smp_find_core_index(uint32_t cpu_id);
int smp_find_core_index_locked(uint32_t cpu_id);
void smp_dispatch_init(void);
void smp_ap_entry(struct limine_mp_info *info);
void smp_ap_bootstrap(void);

#endif
