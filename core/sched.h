#ifndef CORE_SCHED_H
#define CORE_SCHED_H

#include <stdint.h>

#define SCHED_TASK_COUNT 16U
#define SCHED_SLEEP_QUEUE 16U
#define SCHED_QUANTUM_DEFAULT 10U

#define SCHED_STATE_IDLE 0U
#define SCHED_STATE_READY 1U
#define SCHED_STATE_RUNNING 2U
#define SCHED_STATE_SLEEPING 3U
#define SCHED_STATE_BLOCKED 4U
#define SCHED_STATE_DONE 5U

struct sched_task {
    uint32_t id;
    uint32_t state;
    uint32_t priority;
    uint32_t cpu_affinity;
    uint32_t cpu_owner;
    uint64_t rip;
    uint64_t rsp;
    uint64_t rflags;
    uint64_t quantum;
    uint64_t remaining;
    uint64_t wake_tick;
    uint64_t ticks;
    uint64_t preemptions;
    uint64_t sleeps;
    uint64_t wakes;
};

struct sched_cpu_stats {
    uint64_t ticks;
    uint64_t preemptions;
    uint64_t sleeps;
};

void sched_init(void);
void __attribute__((no_caller_saved_registers)) sched_on_tick(void);
uint64_t sched_tick_count(void);
uint32_t sched_current(void);
uint32_t sched_runnable_count(void);
uint32_t sched_sleeping_count(void);
uint64_t sched_preemptions(void);
uint64_t sched_sleeps_total(void);
const struct sched_task *sched_task(uint32_t id);
const struct sched_cpu_stats *sched_cpu_stats(uint32_t cpu);
int sched_spawn(uint64_t rip, uint64_t rsp, uint32_t priority, uint64_t quantum, uint32_t cpu_affinity);
int sched_sleep(uint64_t ticks);
int sched_yield(void);
int sched_self_test(void);

#endif
