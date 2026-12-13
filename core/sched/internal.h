#ifndef CORE_SCHED_INTERNAL_H
#define CORE_SCHED_INTERNAL_H

#include "../sched.h"
#include "../smp.h"
#include "../syncprim.h"
#include "../ipc.h"

extern uint32_t smp_selected_cpu;
extern struct sched_task sched_tasks[SCHED_TASK_COUNT];
extern uint32_t sched_sleep_order[SCHED_SLEEP_QUEUE];
extern uint32_t sched_sleep_len;
extern uint64_t sched_ticks;
extern uint32_t sched_current_id;
extern uint64_t sched_preempt_count;
extern uint64_t sched_sleep_total;
extern struct sched_cpu_stats sched_cpus[SMP_MAX_CPUS];

void sched_sleep_queue_insert(uint32_t id);
void __attribute__((no_caller_saved_registers)) sched_sleep_queue_remove_at(uint32_t index);
void sched_sleep_queue_remove_id(uint32_t id);
void __attribute__((no_caller_saved_registers)) sched_wake_due(void);
uint32_t __attribute__((no_caller_saved_registers)) sched_pick_ready(void);
void __attribute__((no_caller_saved_registers)) sched_switch_to(uint32_t id);

#endif
