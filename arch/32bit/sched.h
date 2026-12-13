#ifndef ARCH_32BIT_SCHED_H
#define ARCH_32BIT_SCHED_H

#include <stdint.h>
#include "width.h"

#define SCHED32_TASK_COUNT 8U
#define SCHED32_SLEEP_QUEUE 8U
#define SCHED32_QUANTUM_DEFAULT 10U
#define SCHED32_TIMER_VECTOR 0x20U

#define SCHED32_STATE_IDLE 0U
#define SCHED32_STATE_READY 1U
#define SCHED32_STATE_RUNNING 2U
#define SCHED32_STATE_SLEEPING 3U
#define SCHED32_STATE_BLOCKED 4U
#define SCHED32_STATE_DONE 5U
#define SCHED32_STATE_CREATED 6U
#define SCHED32_STATE_ZOMBIE 7U
#define SCHED32_STATE_EXITED SCHED32_STATE_ZOMBIE
#define SCHED32_FLAG_BG 1U

struct sched32_task {
    uint8_t id;
    uint8_t state;
    uint8_t priority;
    uint32_t eip;
    uint32_t esp;
    uint32_t ebp;
    uint32_t eflags;
    uint32_t cr3;
    uint32_t esp0;
    uint32_t quantum;
    uint32_t remaining;
    uint32_t wake_tick;
    uint32_t ticks;
    uint32_t preemptions;
    uint32_t sleeps;
    uint32_t pid;
    uint32_t app_id;
    uint32_t parent;
    uint32_t flags;
    uint32_t generation;
    uint32_t exit_code;
    uint8_t waiter;
};

void sched32_init(void);
uint32_t sched32_tick_count(void);
uint8_t sched32_current(void);
uint8_t sched32_runnable_count(void);
uint8_t sched32_sleeping_count(void);
uint32_t sched32_preemptions(void);
const struct sched32_task *sched32_task(uint8_t id);
int sched32_spawn(uint32_t eip, uint32_t esp, uint32_t cr3, uint8_t priority, uint32_t quantum);
int sched32_spawn_bg(uint32_t eip, uint32_t esp, uint32_t cr3, uint8_t priority, uint32_t quantum);
int sched32_sleep(uint32_t ticks);
int sched32_yield(void);
int sched32_block(void);
int sched32_unblock(uint8_t id);
int sched32_exit(uint32_t code);
int sched32_exit_slot(uint8_t id, uint32_t code);
int sched32_wait(uint8_t id, uint32_t *code);
int sched32_reap(uint8_t id);
int sched32_set_background(uint8_t id, uint32_t on);
uint32_t sched32_background(uint8_t id);
uint8_t sched32_blocked_count(void);
uint8_t sched32_exited_count(void);
void sched32_on_tick(void);
int sched32_self_test(void);

#endif
