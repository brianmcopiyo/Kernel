#include "sched.h"
#include "irq.h"
#include "ipc.h"

static struct sched8_task sched8_tasks[SCHED8_SLOT_COUNT];
static uint8_t sched8_ticks = 0;
static uint8_t sched8_epoch = 0;
static uint8_t sched8_current_id = 0;
static uint8_t sched8_preempt_count = 0;
static uint8_t sched8_used = 0;

static void sched8_wake_sleepers(void) {
    uint8_t i;
    for (i = 0; i < SCHED8_SLOT_COUNT; i++) {
        if (sched8_tasks[i].state != SCHED8_STATE_SLEEPING) {
            continue;
        }
        if (sched8_tasks[i].sleep == 0U) {
            sched8_tasks[i].state = SCHED8_STATE_READY;
            sched8_tasks[i].wakes = (uint8_t)(sched8_tasks[i].wakes + 1U);
            continue;
        }
        sched8_tasks[i].sleep = (uint8_t)(sched8_tasks[i].sleep - 1U);
        if (sched8_tasks[i].sleep == 0U) {
            sched8_tasks[i].state = SCHED8_STATE_READY;
            sched8_tasks[i].wakes = (uint8_t)(sched8_tasks[i].wakes + 1U);
        }
    }
}

static uint8_t sched8_next_ready(uint8_t from) {
    uint8_t i;
    for (i = 1; i <= SCHED8_SLOT_COUNT; i++) {
        uint8_t id = (uint8_t)((from + i) % SCHED8_SLOT_COUNT);
        if (sched8_tasks[id].state == SCHED8_STATE_READY ||
            (sched8_tasks[id].state == SCHED8_STATE_RUNNING && id != sched8_current_id)) {
            return id;
        }
    }
    return from;
}

static void sched8_switch_to(uint8_t id) {
    if (id >= SCHED8_SLOT_COUNT) {
        return;
    }
    if (sched8_tasks[sched8_current_id].state == SCHED8_STATE_RUNNING) {
        sched8_tasks[sched8_current_id].state = SCHED8_STATE_READY;
    }
    sched8_current_id = id;
    sched8_tasks[id].state = SCHED8_STATE_RUNNING;
    sched8_tasks[id].remaining = sched8_tasks[id].quantum;
}

void sched8_init(void) {
    uint8_t i;
    for (i = 0; i < SCHED8_SLOT_COUNT; i++) {
        sched8_tasks[i].id = i;
        sched8_tasks[i].state = SCHED8_STATE_IDLE;
        sched8_tasks[i].quantum = SCHED8_QUANTUM_DEFAULT;
        sched8_tasks[i].remaining = 0;
        sched8_tasks[i].sleep = 0;
        sched8_tasks[i].ticks = 0;
        sched8_tasks[i].yields = 0;
        sched8_tasks[i].wakes = 0;
        sched8_tasks[i].flags = 0;
        sched8_tasks[i].app_id = i;
        sched8_tasks[i].exit_code = 0;
        sched8_tasks[i].generation = 0;
        sched8_tasks[i].waiter = 0xFFU;
    }
    sched8_ticks = 0;
    sched8_epoch = 0;
    sched8_preempt_count = 0;
    sched8_used = 1;
    sched8_tasks[0].state = SCHED8_STATE_RUNNING;
    sched8_tasks[0].quantum = SCHED8_QUANTUM_DEFAULT;
    sched8_tasks[0].remaining = SCHED8_QUANTUM_DEFAULT;
    sched8_current_id = 0;
}

uint8_t sched8_tick_count(void) {
    return sched8_ticks;
}

uint8_t sched8_tick_epoch(void) {
    return sched8_epoch;
}

uint8_t sched8_current(void) {
    return sched8_current_id;
}

uint8_t sched8_runnable_count(void) {
    uint8_t i;
    uint8_t n = 0;
    for (i = 0; i < SCHED8_SLOT_COUNT; i++) {
        if (sched8_tasks[i].state == SCHED8_STATE_READY ||
            sched8_tasks[i].state == SCHED8_STATE_RUNNING) {
            n = (uint8_t)(n + 1U);
        }
    }
    return n;
}

uint8_t sched8_sleeping_count(void) {
    uint8_t i;
    uint8_t n = 0;
    for (i = 0; i < SCHED8_SLOT_COUNT; i++) {
        if (sched8_tasks[i].state == SCHED8_STATE_SLEEPING) {
            n = (uint8_t)(n + 1U);
        }
    }
    return n;
}

uint8_t sched8_preemptions(void) {
    return sched8_preempt_count;
}

const struct sched8_task *sched8_task(uint8_t id) {
    if (id >= SCHED8_SLOT_COUNT) {
        return 0;
    }
    return &sched8_tasks[id];
}

int sched8_spawn(uint8_t quantum) {
    uint8_t i;
    if (quantum == 0U) {
        quantum = SCHED8_QUANTUM_DEFAULT;
    }
    for (i = 0; i < SCHED8_SLOT_COUNT; i++) {
        if (sched8_tasks[i].state == SCHED8_STATE_IDLE) {
            sched8_tasks[i].state = SCHED8_STATE_READY;
            sched8_tasks[i].quantum = quantum;
            sched8_tasks[i].remaining = quantum;
            sched8_tasks[i].sleep = 0;
            sched8_tasks[i].flags = 0;
            sched8_tasks[i].app_id = i;
            sched8_tasks[i].exit_code = 0;
            sched8_tasks[i].generation = variant_add8_sat(sched8_tasks[i].generation, 1U);
            sched8_tasks[i].waiter = 0xFFU;
            if (i >= sched8_used) {
                sched8_used = (uint8_t)(i + 1U);
            }
            return (int)i;
        }
    }
    return -1;
}

int sched8_spawn_bg(uint8_t quantum) {
    int id = sched8_spawn(quantum);
    if (id < 0) {
        return -1;
    }
    sched8_tasks[id].flags = (uint8_t)(sched8_tasks[id].flags | SCHED8_FLAG_BG);
    return id;
}

uint8_t sched8_blocked_count(void) {
    uint8_t i;
    uint8_t n = 0;
    for (i = 0; i < SCHED8_SLOT_COUNT; i++) {
        if (sched8_tasks[i].state == SCHED8_STATE_BLOCKED) {
            n = (uint8_t)(n + 1U);
        }
    }
    return n;
}

uint8_t sched8_exited_count(void) {
    uint8_t i;
    uint8_t n = 0;
    for (i = 0; i < SCHED8_SLOT_COUNT; i++) {
        if (sched8_tasks[i].state == SCHED8_STATE_EXITED) {
            n = (uint8_t)(n + 1U);
        }
    }
    return n;
}

int sched8_set_background(uint8_t id, uint8_t on) {
    if (id >= SCHED8_SLOT_COUNT) {
        return -1;
    }
    if (on) {
        sched8_tasks[id].flags = (uint8_t)(sched8_tasks[id].flags | SCHED8_FLAG_BG);
    } else {
        sched8_tasks[id].flags = (uint8_t)(sched8_tasks[id].flags & (uint8_t)~SCHED8_FLAG_BG);
    }
    return 0;
}

uint8_t sched8_background(uint8_t id) {
    if (id >= SCHED8_SLOT_COUNT) {
        return 0;
    }
    return (uint8_t)((sched8_tasks[id].flags & SCHED8_FLAG_BG) != 0U ? 1U : 0U);
}

int sched8_block(void) {
    uint8_t next;
    if (sched8_tasks[sched8_current_id].state != SCHED8_STATE_RUNNING &&
        sched8_tasks[sched8_current_id].state != SCHED8_STATE_READY) {
        return -1;
    }
    sched8_tasks[sched8_current_id].state = SCHED8_STATE_BLOCKED;
    next = sched8_next_ready(sched8_current_id);
    if (next != sched8_current_id && sched8_tasks[next].state == SCHED8_STATE_READY) {
        sched8_switch_to(next);
    }
    return 0;
}

int sched8_unblock(uint8_t id) {
    if (id >= SCHED8_SLOT_COUNT || sched8_tasks[id].state != SCHED8_STATE_BLOCKED) {
        return -1;
    }
    sched8_tasks[id].state = SCHED8_STATE_READY;
    sched8_tasks[id].wakes = variant_add8_sat(sched8_tasks[id].wakes, 1U);
    return 0;
}

int sched8_exit_slot(uint8_t id, uint8_t code) {
    uint8_t waiter;
    if (id >= SCHED8_SLOT_COUNT || sched8_tasks[id].state == SCHED8_STATE_IDLE) {
        return -1;
    }
    sched8_tasks[id].exit_code = code;
    sched8_tasks[id].state = SCHED8_STATE_EXITED;
    waiter = sched8_tasks[id].waiter;
    if (waiter < SCHED8_SLOT_COUNT && sched8_tasks[waiter].state == SCHED8_STATE_BLOCKED) {
        (void)sched8_unblock(waiter);
        sched8_tasks[id].waiter = 0xFFU;
    }
    if (sync8_owner() == id) {
        (void)sync8_unlock(id);
    }
    if (sched8_current_id == id) {
        uint8_t next = sched8_next_ready(id);
        if (next != id && sched8_tasks[next].state == SCHED8_STATE_READY) {
            sched8_switch_to(next);
        } else if (id != 0U) {
            sched8_current_id = 0;
            if (sched8_tasks[0].state != SCHED8_STATE_EXITED) {
                sched8_tasks[0].state = SCHED8_STATE_RUNNING;
            }
        }
    }
    return 0;
}

int sched8_exit(uint8_t code) {
    return sched8_exit_slot(sched8_current_id, code);
}

int sched8_wait(uint8_t id, uint8_t *code) {
    if (id >= SCHED8_SLOT_COUNT || id == sched8_current_id) {
        return -1;
    }
    if (sched8_tasks[id].state == SCHED8_STATE_EXITED) {
        if (code) {
            *code = sched8_tasks[id].exit_code;
        }
        return 0;
    }
    if (sched8_tasks[id].state == SCHED8_STATE_IDLE) {
        return -1;
    }
    if (sched8_tasks[id].waiter < SCHED8_SLOT_COUNT &&
        sched8_tasks[id].waiter != sched8_current_id &&
        sched8_tasks[sched8_tasks[id].waiter].state == SCHED8_STATE_BLOCKED) {
        return -1;
    }
    sched8_tasks[id].waiter = sched8_current_id;
    return sched8_block();
}

int sched8_reap(uint8_t id) {
    if (id >= SCHED8_SLOT_COUNT || sched8_tasks[id].state != SCHED8_STATE_EXITED) {
        return -1;
    }
    sched8_tasks[id].state = SCHED8_STATE_IDLE;
    sched8_tasks[id].flags = 0;
    sched8_tasks[id].waiter = 0xFFU;
    sched8_tasks[id].generation = variant_add8_sat(sched8_tasks[id].generation, 1U);
    return 0;
}

int sched8_sleep(uint8_t ticks) {
    if (ticks == 0U) {
        return 0;
    }
    sched8_tasks[sched8_current_id].state = SCHED8_STATE_SLEEPING;
    sched8_tasks[sched8_current_id].sleep = ticks;
    {
        uint8_t next = sched8_next_ready(sched8_current_id);
        if (next == sched8_current_id &&
            sched8_tasks[next].state == SCHED8_STATE_SLEEPING) {
            sched8_current_id = 0;
            if (sched8_tasks[0].state == SCHED8_STATE_SLEEPING) {
                return 0;
            }
        }
        if (sched8_tasks[next].state == SCHED8_STATE_READY) {
            sched8_switch_to(next);
        }
    }
    return 0;
}

int sched8_yield(void) {
    uint8_t next;
    sched8_tasks[sched8_current_id].yields =
        (uint8_t)(sched8_tasks[sched8_current_id].yields + 1U);
    next = sched8_next_ready(sched8_current_id);
    if (next != sched8_current_id && sched8_tasks[next].state == SCHED8_STATE_READY) {
        sched8_switch_to(next);
        return 1;
    }
    sched8_tasks[sched8_current_id].remaining = sched8_tasks[sched8_current_id].quantum;
    return 0;
}

void sched8_on_tick(void) {
    uint8_t prev = sched8_ticks;
    irq8_raise(IRQ8_TIMER);
    sched8_ticks = (uint8_t)(sched8_ticks + 1U);
    if (sched8_ticks < prev) {
        sched8_epoch = (uint8_t)(sched8_epoch + 1U);
    }
    if (sched8_tasks[sched8_current_id].state == SCHED8_STATE_RUNNING) {
        sched8_tasks[sched8_current_id].ticks =
            (uint8_t)(sched8_tasks[sched8_current_id].ticks + 1U);
        if (sched8_tasks[sched8_current_id].remaining > 0U) {
            sched8_tasks[sched8_current_id].remaining =
                (uint8_t)(sched8_tasks[sched8_current_id].remaining - 1U);
        }
    }
    sched8_wake_sleepers();
    if (sched8_tasks[sched8_current_id].state != SCHED8_STATE_RUNNING ||
        sched8_tasks[sched8_current_id].remaining == 0U) {
        uint8_t next = sched8_next_ready(sched8_current_id);
        if (next != sched8_current_id &&
            (sched8_tasks[next].state == SCHED8_STATE_READY ||
             sched8_tasks[next].state == SCHED8_STATE_RUNNING)) {
            sched8_preempt_count = (uint8_t)(sched8_preempt_count + 1U);
            sched8_switch_to(next);
        } else if (sched8_tasks[sched8_current_id].state == SCHED8_STATE_RUNNING) {
            sched8_tasks[sched8_current_id].remaining =
                sched8_tasks[sched8_current_id].quantum;
        }
    }
    irq8_clear(IRQ8_TIMER);
}

int sched8_self_test(void) {
    int id;
    sched8_init();
    id = sched8_spawn(2U);
    if (id < 1) {
        return -1;
    }
    if (sched8_sleep(2U) != 0) {
        return -1;
    }
    if (sched8_sleeping_count() == 0U) {
        return -1;
    }
    sched8_on_tick();
    sched8_on_tick();
    if (sched8_tick_count() != 2U) {
        return -1;
    }
    if (sched8_task(0)->state != SCHED8_STATE_READY &&
        sched8_task(0)->state != SCHED8_STATE_RUNNING) {
        return -1;
    }
    (void)sched8_yield();
    if (sched8_runnable_count() == 0U) {
        return -1;
    }
    {
        int bg = sched8_spawn_bg(2U);
        uint8_t code = 0xFFU;
        if (bg < 1) {
            return -1;
        }
        if (sched8_background((uint8_t)bg) != 1U) {
            return -1;
        }
        if (sched8_exit_slot((uint8_t)bg, 7U) != 0) {
            return -1;
        }
        if (sched8_exited_count() == 0U) {
            return -1;
        }
        if (sched8_wait((uint8_t)bg, &code) != 0 || code != 7U) {
            return -1;
        }
        if (sched8_reap((uint8_t)bg) != 0) {
            return -1;
        }
    }
    return 0;
}
