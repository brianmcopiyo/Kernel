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
};

void sched16_init(void);
uint16_t sched16_tick_count(void);
uint8_t sched16_current(void);
uint8_t sched16_runnable_count(void);
uint8_t sched16_sleeping_count(void);
uint16_t sched16_preemptions(void);
const struct sched16_task *sched16_task(uint8_t id);
int sched16_spawn(uint16_t cs, uint16_t ip, uint16_t ss, uint16_t sp, uint16_t ds, uint16_t quantum);
int sched16_sleep(uint16_t ticks);
int sched16_yield(void);
void sched16_on_tick(void);
int sched16_self_test(void);

#endif
