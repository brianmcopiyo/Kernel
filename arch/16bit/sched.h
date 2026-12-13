#ifndef ARCH_16BIT_SCHED_H
#define ARCH_16BIT_SCHED_H

#include <stdint.h>
#include "width.h"

#define SCHED16_TASK_COUNT 8U
#define SCHED16_QUANTUM_DEFAULT 8U
#define SCHED16_TIMER_VECTOR 0x1CU

#define SCHED16_STATE_IDLE 0U
#define SCHED16_STATE_READY 1U
#define SCHED16_STATE_RUNNING 2U
#define SCHED16_STATE_SLEEPING 3U
#define SCHED16_STATE_DONE 4U
#define SCHED16_STATE_EXITED SCHED16_STATE_DONE
#define SCHED16_STATE_BLOCKED 5U
#define SCHED16_FLAG_BG 1U
#define SCHED16_STACK_LIMIT 0x0100U

struct sched16_task {
    uint8_t id;
    uint8_t state;
    uint16_t cs;
    uint16_t ip;
    uint16_t ss;
    uint16_t sp;
    uint16_t ds;
    uint16_t quantum;
    uint16_t remaining;
    uint16_t sleep;
    uint16_t ticks;
    uint16_t preemptions;
    uint16_t wakes;
    uint16_t flags;
    uint16_t app_id;
    uint16_t parent;
    uint16_t thread_id;
    uint16_t stack_limit;
    uint16_t exit_code;
    uint16_t generation;
    uint8_t waiter;
};

void sched16_init(void);
uint16_t sched16_tick_count(void);
uint8_t sched16_current(void);
uint8_t sched16_runnable_count(void);
uint8_t sched16_sleeping_count(void);
uint16_t sched16_preemptions(void);
const struct sched16_task *sched16_task(uint8_t id);
int sched16_spawn(uint16_t cs, uint16_t ip, uint16_t ss, uint16_t sp, uint16_t ds, uint16_t quantum);
int sched16_spawn_bg(uint16_t cs, uint16_t ip, uint16_t ss, uint16_t sp, uint16_t ds, uint16_t quantum);
int sched16_sleep(uint16_t ticks);
int sched16_yield(void);
int sched16_block(void);
int sched16_unblock(uint8_t id);
int sched16_exit(uint16_t code);
int sched16_exit_slot(uint8_t id, uint16_t code);
int sched16_wait(uint8_t id, uint16_t *code);
int sched16_reap(uint8_t id);
int sched16_set_background(uint8_t id, uint16_t on);
uint16_t sched16_background(uint8_t id);
int sched16_stack_ok(uint8_t id);
uint8_t sched16_blocked_count(void);
uint8_t sched16_exited_count(void);
void sched16_on_tick(void);
int sched16_self_test(void);

#endif
