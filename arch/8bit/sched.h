#ifndef ARCH_8BIT_SCHED_H
#define ARCH_8BIT_SCHED_H

#include <stdint.h>
#include "width.h"

#define SCHED8_SLOT_COUNT 8U
#define SCHED8_QUANTUM_DEFAULT 4U

#define SCHED8_STATE_IDLE 0U
#define SCHED8_STATE_READY 1U
#define SCHED8_STATE_RUNNING 2U
#define SCHED8_STATE_SLEEPING 3U
#define SCHED8_STATE_DONE 4U
#define SCHED8_STATE_EXITED SCHED8_STATE_DONE
#define SCHED8_STATE_BLOCKED 5U
#define SCHED8_FLAG_BG 1U

struct sched8_task {
    uint8_t id;
    uint8_t state;
    uint8_t quantum;
    uint8_t remaining;
    uint8_t sleep;
    uint8_t ticks;
    uint8_t yields;
    uint8_t wakes;
    uint8_t flags;
    uint8_t app_id;
    uint8_t exit_code;
    uint8_t generation;
    uint8_t waiter;
};

void sched8_init(void);
uint8_t sched8_tick_count(void);
uint8_t sched8_tick_epoch(void);
uint8_t sched8_current(void);
uint8_t sched8_runnable_count(void);
uint8_t sched8_sleeping_count(void);
uint8_t sched8_preemptions(void);
const struct sched8_task *sched8_task(uint8_t id);
int sched8_spawn(uint8_t quantum);
int sched8_spawn_bg(uint8_t quantum);
int sched8_sleep(uint8_t ticks);
int sched8_yield(void);
int sched8_block(void);
int sched8_unblock(uint8_t id);
int sched8_exit(uint8_t code);
int sched8_exit_slot(uint8_t id, uint8_t code);
int sched8_wait(uint8_t id, uint8_t *code);
int sched8_reap(uint8_t id);
int sched8_set_background(uint8_t id, uint8_t on);
uint8_t sched8_background(uint8_t id);
uint8_t sched8_blocked_count(void);
uint8_t sched8_exited_count(void);
void sched8_on_tick(void);
int sched8_self_test(void);

#endif
