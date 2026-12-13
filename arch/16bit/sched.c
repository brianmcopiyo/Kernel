#include "sched.h"
#include "interrupt.h"
#include "ipc.h"

static struct sched16_task sched16_tasks[SCHED16_TASK_COUNT];
static uint16_t sched16_ticks = 0;
static uint8_t sched16_current_id = 0;
static uint16_t sched16_preempt_count = 0;

static void sched16_wake_sleepers(void) {
    uint8_t i;
    for (i = 0; i < SCHED16_TASK_COUNT; i++) {
        if (sched16_tasks[i].state != SCHED16_STATE_SLEEPING) {
            continue;
        }
        if (sched16_tasks[i].sleep == 0U) {
            sched16_tasks[i].state = SCHED16_STATE_READY;
            sched16_tasks[i].wakes = (uint16_t)(sched16_tasks[i].wakes + 1U);
            continue;
        }
        sched16_tasks[i].sleep = (uint16_t)(sched16_tasks[i].sleep - 1U);
        if (sched16_tasks[i].sleep == 0U) {
            sched16_tasks[i].state = SCHED16_STATE_READY;
            sched16_tasks[i].wakes = (uint16_t)(sched16_tasks[i].wakes + 1U);
        }
    }
}

static uint8_t sched16_next_ready(uint8_t from) {
    uint8_t i;
    for (i = 1; i <= SCHED16_TASK_COUNT; i++) {
        uint8_t id = (uint8_t)((from + i) % SCHED16_TASK_COUNT);
        if (sched16_tasks[id].state == SCHED16_STATE_READY) {
            return id;
        }
    }
    return from;
}

static int sched16_context_ok(uint16_t cs, uint16_t ip, uint16_t ss, uint16_t sp) {
    if (!interrupt16_segment_limit_ok(cs, ip)) {
        return 0;
    }
    if (!interrupt16_segment_limit_ok(ss, sp)) {
        return 0;
    }
    if (!interrupt16_linear_ok(variant_cs_ip(cs, ip))) {
        return 0;
    }
    if (!interrupt16_linear_ok(variant_segment_address(ss, sp))) {
        return 0;
    }
    if (sp < SCHED16_STACK_LIMIT) {
        return 0;
    }
    return 1;
}

int sched16_stack_ok(uint8_t id) {
    if (id >= SCHED16_TASK_COUNT) {
        return 0;
    }
    return sched16_context_ok(sched16_tasks[id].cs, sched16_tasks[id].ip,
                              sched16_tasks[id].ss, sched16_tasks[id].sp);
}

static void sched16_switch_to(uint8_t id) {
    if (id >= SCHED16_TASK_COUNT) {
        return;
    }
    if (sched16_tasks[sched16_current_id].state == SCHED16_STATE_RUNNING) {
        sched16_tasks[sched16_current_id].state = SCHED16_STATE_READY;
    }
    sched16_current_id = id;
    sched16_tasks[id].state = SCHED16_STATE_RUNNING;
    sched16_tasks[id].remaining = sched16_tasks[id].quantum;
}

void sched16_init(void) {
    uint8_t i;
    for (i = 0; i < SCHED16_TASK_COUNT; i++) {
        sched16_tasks[i].id = i;
        sched16_tasks[i].state = SCHED16_STATE_IDLE;
        sched16_tasks[i].cs = 0;
        sched16_tasks[i].ip = 0;
        sched16_tasks[i].ss = 0;
        sched16_tasks[i].sp = 0;
        sched16_tasks[i].ds = 0;
        sched16_tasks[i].quantum = SCHED16_QUANTUM_DEFAULT;
        sched16_tasks[i].remaining = 0;
        sched16_tasks[i].sleep = 0;
        sched16_tasks[i].ticks = 0;
        sched16_tasks[i].preemptions = 0;
        sched16_tasks[i].wakes = 0;
        sched16_tasks[i].flags = 0;
        sched16_tasks[i].app_id = i;
        sched16_tasks[i].parent = 0;
        sched16_tasks[i].thread_id = i;
        sched16_tasks[i].stack_limit = SCHED16_STACK_LIMIT;
        sched16_tasks[i].exit_code = 0;
        sched16_tasks[i].generation = 0;
        sched16_tasks[i].waiter = 0xFFU;
    }
    sched16_ticks = 0;
    sched16_preempt_count = 0;
    sched16_current_id = 0;
    sched16_tasks[0].state = SCHED16_STATE_RUNNING;
    sched16_tasks[0].cs = 0x07C0U;
    sched16_tasks[0].ip = 0x0000U;
    sched16_tasks[0].ss = 0x0000U;
    sched16_tasks[0].sp = 0xFFFEu;
    sched16_tasks[0].ds = 0x1000U;
    sched16_tasks[0].quantum = SCHED16_QUANTUM_DEFAULT;
    sched16_tasks[0].remaining = SCHED16_QUANTUM_DEFAULT;
    sched16_tasks[0].stack_limit = SCHED16_STACK_LIMIT;
    sched16_tasks[0].app_id = 0;
    sched16_tasks[0].thread_id = 0;
    interrupt16_set_vector(SCHED16_TIMER_VECTOR, 0xF000U, 0x1C00U);
}

uint16_t sched16_tick_count(void) {
    return sched16_ticks;
}

uint8_t sched16_current(void) {
    return sched16_current_id;
}

uint8_t sched16_runnable_count(void) {
    uint8_t i;
    uint8_t n = 0;
    for (i = 0; i < SCHED16_TASK_COUNT; i++) {
        if (sched16_tasks[i].state == SCHED16_STATE_READY ||
            sched16_tasks[i].state == SCHED16_STATE_RUNNING) {
            n = (uint8_t)(n + 1U);
        }
    }
    return n;
}

uint8_t sched16_sleeping_count(void) {
    uint8_t i;
    uint8_t n = 0;
    for (i = 0; i < SCHED16_TASK_COUNT; i++) {
        if (sched16_tasks[i].state == SCHED16_STATE_SLEEPING) {
            n = (uint8_t)(n + 1U);
        }
    }
    return n;
}

uint16_t sched16_preemptions(void) {
    return sched16_preempt_count;
}

const struct sched16_task *sched16_task(uint8_t id) {
    if (id >= SCHED16_TASK_COUNT) {
        return 0;
    }
    return &sched16_tasks[id];
}

int sched16_spawn(uint16_t cs, uint16_t ip, uint16_t ss, uint16_t sp, uint16_t ds, uint16_t quantum) {
    uint8_t i;
    if (!sched16_context_ok(cs, ip, ss, sp)) {
        return -1;
    }
    if (quantum == 0U) {
        quantum = SCHED16_QUANTUM_DEFAULT;
    }
    for (i = 0; i < SCHED16_TASK_COUNT; i++) {
        if (sched16_tasks[i].state == SCHED16_STATE_IDLE) {
            sched16_tasks[i].state = SCHED16_STATE_READY;
            sched16_tasks[i].cs = cs;
            sched16_tasks[i].ip = variant_offset16(ip);
            sched16_tasks[i].ss = ss;
            sched16_tasks[i].sp = variant_offset16(sp);
            sched16_tasks[i].ds = ds;
            sched16_tasks[i].quantum = quantum;
            sched16_tasks[i].remaining = quantum;
            sched16_tasks[i].sleep = 0;
            sched16_tasks[i].flags = 0;
            sched16_tasks[i].app_id = i;
            sched16_tasks[i].parent = sched16_current_id;
            sched16_tasks[i].thread_id = i;
            sched16_tasks[i].stack_limit = SCHED16_STACK_LIMIT;
            sched16_tasks[i].exit_code = 0;
            sched16_tasks[i].generation = (uint16_t)(sched16_tasks[i].generation + 1U);
            sched16_tasks[i].waiter = 0xFFU;
            return (int)i;
        }
    }
    return -1;
}

int sched16_spawn_bg(uint16_t cs, uint16_t ip, uint16_t ss, uint16_t sp, uint16_t ds, uint16_t quantum) {
    int id = sched16_spawn(cs, ip, ss, sp, ds, quantum);
    if (id < 0) {
        return -1;
    }
    sched16_tasks[id].flags = (uint16_t)(sched16_tasks[id].flags | SCHED16_FLAG_BG);
    return id;
}

uint8_t sched16_blocked_count(void) {
    uint8_t i;
    uint8_t n = 0;
    for (i = 0; i < SCHED16_TASK_COUNT; i++) {
        if (sched16_tasks[i].state == SCHED16_STATE_BLOCKED) {
            n = (uint8_t)(n + 1U);
        }
    }
    return n;
}

uint8_t sched16_exited_count(void) {
    uint8_t i;
    uint8_t n = 0;
    for (i = 0; i < SCHED16_TASK_COUNT; i++) {
        if (sched16_tasks[i].state == SCHED16_STATE_EXITED) {
            n = (uint8_t)(n + 1U);
        }
    }
    return n;
}

int sched16_set_background(uint8_t id, uint16_t on) {
    if (id >= SCHED16_TASK_COUNT) {
        return -1;
    }
    if (on) {
        sched16_tasks[id].flags = (uint16_t)(sched16_tasks[id].flags | SCHED16_FLAG_BG);
    } else {
        sched16_tasks[id].flags = (uint16_t)(sched16_tasks[id].flags & (uint16_t)~SCHED16_FLAG_BG);
    }
    return 0;
}

uint16_t sched16_background(uint8_t id) {
    if (id >= SCHED16_TASK_COUNT) {
        return 0;
    }
    return (uint16_t)((sched16_tasks[id].flags & SCHED16_FLAG_BG) != 0U ? 1U : 0U);
}

int sched16_block(void) {
    uint8_t next;
    if (sched16_tasks[sched16_current_id].state != SCHED16_STATE_RUNNING &&
        sched16_tasks[sched16_current_id].state != SCHED16_STATE_READY) {
        return -1;
    }
    sched16_tasks[sched16_current_id].state = SCHED16_STATE_BLOCKED;
    next = sched16_next_ready(sched16_current_id);
    if (next != sched16_current_id && sched16_tasks[next].state == SCHED16_STATE_READY) {
        sched16_switch_to(next);
    }
    return 0;
}

int sched16_unblock(uint8_t id) {
    if (id >= SCHED16_TASK_COUNT || sched16_tasks[id].state != SCHED16_STATE_BLOCKED) {
        return -1;
    }
    sched16_tasks[id].state = SCHED16_STATE_READY;
    sched16_tasks[id].wakes = (uint16_t)(sched16_tasks[id].wakes + 1U);
    return 0;
}

int sched16_exit_slot(uint8_t id, uint16_t code) {
    uint8_t waiter;
    if (id >= SCHED16_TASK_COUNT || sched16_tasks[id].state == SCHED16_STATE_IDLE) {
        return -1;
    }
    sched16_tasks[id].exit_code = code;
    sched16_tasks[id].state = SCHED16_STATE_EXITED;
    waiter = sched16_tasks[id].waiter;
    if (waiter < SCHED16_TASK_COUNT && sched16_tasks[waiter].state == SCHED16_STATE_BLOCKED) {
        (void)sched16_unblock(waiter);
        sched16_tasks[id].waiter = 0xFFU;
    }
    (void)sync16_mutex_release((uint16_t)id);
    if (sched16_current_id == id) {
        uint8_t next = sched16_next_ready(id);
        if (next != id && sched16_tasks[next].state == SCHED16_STATE_READY) {
            sched16_switch_to(next);
        } else if (id != 0U) {
            sched16_current_id = 0;
            if (sched16_tasks[0].state != SCHED16_STATE_EXITED) {
                sched16_tasks[0].state = SCHED16_STATE_RUNNING;
            }
        }
    }
    return 0;
}

int sched16_exit(uint16_t code) {
    return sched16_exit_slot(sched16_current_id, code);
}

int sched16_wait(uint8_t id, uint16_t *code) {
    if (id >= SCHED16_TASK_COUNT || id == sched16_current_id) {
        return -1;
    }
    if (sched16_tasks[id].state == SCHED16_STATE_EXITED) {
        if (code) {
            *code = sched16_tasks[id].exit_code;
        }
        return 0;
    }
    if (sched16_tasks[id].state == SCHED16_STATE_IDLE) {
        return -1;
    }
    if (sched16_tasks[id].waiter < SCHED16_TASK_COUNT &&
        sched16_tasks[id].waiter != sched16_current_id &&
        sched16_tasks[sched16_tasks[id].waiter].state == SCHED16_STATE_BLOCKED) {
        return -1;
    }
    sched16_tasks[id].waiter = sched16_current_id;
    return sched16_block();
}

int sched16_reap(uint8_t id) {
    if (id >= SCHED16_TASK_COUNT || sched16_tasks[id].state != SCHED16_STATE_EXITED) {
        return -1;
    }
    sched16_tasks[id].state = SCHED16_STATE_IDLE;
    sched16_tasks[id].flags = 0;
    sched16_tasks[id].waiter = 0xFFU;
    sched16_tasks[id].generation = (uint16_t)(sched16_tasks[id].generation + 1U);
    return 0;
}

int sched16_sleep(uint16_t ticks) {
    uint8_t next;
    if (ticks == 0U) {
        return 0;
    }
    sched16_tasks[sched16_current_id].state = SCHED16_STATE_SLEEPING;
    sched16_tasks[sched16_current_id].sleep = ticks;
    next = sched16_next_ready(sched16_current_id);
    if (next != sched16_current_id) {
        sched16_switch_to(next);
    }
    return 0;
}

int sched16_yield(void) {
    uint8_t next = sched16_next_ready(sched16_current_id);
    if (next != sched16_current_id) {
        sched16_switch_to(next);
        return 1;
    }
    sched16_tasks[sched16_current_id].remaining = sched16_tasks[sched16_current_id].quantum;
    return 0;
}

void sched16_on_tick(void) {
    struct interrupt16_entry entry = interrupt16_get_vector(SCHED16_TIMER_VECTOR);
    sched16_ticks = (uint16_t)(sched16_ticks + 1U);
    if (sched16_tasks[sched16_current_id].state == SCHED16_STATE_RUNNING) {
        sched16_tasks[sched16_current_id].ticks =
            (uint16_t)(sched16_tasks[sched16_current_id].ticks + 1U);
        if (sched16_tasks[sched16_current_id].remaining > 0U) {
            sched16_tasks[sched16_current_id].remaining =
                (uint16_t)(sched16_tasks[sched16_current_id].remaining - 1U);
        }
        sched16_tasks[sched16_current_id].ip =
            variant_offset16_add(sched16_tasks[sched16_current_id].ip, 1U);
        (void)entry;
    }
    sched16_wake_sleepers();
    if (sched16_tasks[sched16_current_id].state != SCHED16_STATE_RUNNING ||
        sched16_tasks[sched16_current_id].remaining == 0U) {
        uint8_t next = sched16_next_ready(sched16_current_id);
        if (next != sched16_current_id) {
            sched16_preempt_count = (uint16_t)(sched16_preempt_count + 1U);
            sched16_tasks[sched16_current_id].preemptions =
                (uint16_t)(sched16_tasks[sched16_current_id].preemptions + 1U);
            sched16_switch_to(next);
        } else if (sched16_tasks[sched16_current_id].state == SCHED16_STATE_RUNNING) {
            sched16_tasks[sched16_current_id].remaining =
                sched16_tasks[sched16_current_id].quantum;
        }
    }
}

int sched16_self_test(void) {
    int id;
    sched16_init();
    if (interrupt16_vector_segment(SCHED16_TIMER_VECTOR) != 0xF000U) {
        return -1;
    }
    id = sched16_spawn(0x07C0U, 0x0100U, 0x0000U, 0x0400U, 0x1000U, 2U);
    if (id < 1) {
        return -1;
    }
    if (sched16_spawn(0xFFFFU, 0xFFFFU, 0xFFFFU, 0xFFFFU, 0x1000U, 2U) >= 0) {
        return -1;
    }
    if (sched16_sleep(1U) != 0) {
        return -1;
    }
    sched16_on_tick();
    if (sched16_tick_count() != 1U) {
        return -1;
    }
    if (sched16_sleeping_count() > 1U) {
        return -1;
    }
    (void)sched16_yield();
    {
        int bg = sched16_spawn_bg(0x07C0U, 0x0100U, 0x0000U, 0x0400U, 0x1000U, 2U);
        uint16_t code = 0xFFFFU;
        if (bg < 1) {
            return -1;
        }
        if (sched16_background((uint8_t)bg) != 1U || !sched16_stack_ok((uint8_t)bg)) {
            return -1;
        }
        if (sched16_exit_slot((uint8_t)bg, 9U) != 0) {
            return -1;
        }
        if (sched16_wait((uint8_t)bg, &code) != 0 || code != 9U) {
            return -1;
        }
        if (sched16_reap((uint8_t)bg) != 0) {
            return -1;
        }
    }
    return 0;
}
