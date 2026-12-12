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

struct sched8_task {
    uint8_t id;
    uint8_t state;
    uint8_t quantum;
    uint8_t remaining;
    uint8_t sleep;
    uint8_t ticks;
    uint8_t yields;
    uint8_t wakes;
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
int sched8_sleep(uint8_t ticks);
int sched8_yield(void);
void sched8_on_tick(void);
int sched8_self_test(void);

#endif
