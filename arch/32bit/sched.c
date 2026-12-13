#include "sched.h"
#include "interrupt.h"

static struct sched32_task sched32_tasks[SCHED32_TASK_COUNT];
static uint8_t sched32_sleep_order[SCHED32_SLEEP_QUEUE];
static uint8_t sched32_sleep_len = 0;
static uint32_t sched32_ticks = 0;
static uint8_t sched32_current_id = 0;
static uint32_t sched32_preempt_count = 0;

static void sched32_sleep_queue_insert(uint8_t id) {
    uint8_t i;
    uint8_t pos = sched32_sleep_len;
    if (sched32_sleep_len >= SCHED32_SLEEP_QUEUE) {
        return;
    }
    for (i = 0; i < sched32_sleep_len; i++) {
        if (sched32_tasks[id].wake_tick < sched32_tasks[sched32_sleep_order[i]].wake_tick) {
            pos = i;
            break;
        }
    }
    for (i = sched32_sleep_len; i > pos; i--) {
        sched32_sleep_order[i] = sched32_sleep_order[i - 1U];
    }
    sched32_sleep_order[pos] = id;
    sched32_sleep_len = (uint8_t)(sched32_sleep_len + 1U);
}

static void sched32_sleep_queue_remove_at(uint8_t index) {
    uint8_t i;
    if (index >= sched32_sleep_len) {
        return;
    }
    for (i = index; i + 1U < sched32_sleep_len; i++) {
        sched32_sleep_order[i] = sched32_sleep_order[i + 1U];
    }
    sched32_sleep_len = (uint8_t)(sched32_sleep_len - 1U);
}

static void sched32_wake_due(void) {
    while (sched32_sleep_len > 0U) {
        uint8_t id = sched32_sleep_order[0];
        if (sched32_tasks[id].wake_tick > sched32_ticks) {
            break;
        }
        sched32_tasks[id].state = SCHED32_STATE_READY;
        sched32_tasks[id].wake_tick = 0;
        sched32_sleep_queue_remove_at(0);
    }
}

static uint8_t sched32_pick_ready(void) {
    uint8_t best = 0xFFU;
    uint8_t best_pri = 0xFFU;
    uint8_t i;
    for (i = 0; i < SCHED32_TASK_COUNT; i++) {
        if (sched32_tasks[i].state != SCHED32_STATE_READY) {
            continue;
        }
        if (best == 0xFFU || sched32_tasks[i].priority < best_pri ||
            (sched32_tasks[i].priority == best_pri && i > best)) {
            best = i;
            best_pri = sched32_tasks[i].priority;
        }
    }
    return best;
}

static void sched32_switch_to(uint8_t id) {
    if (id >= SCHED32_TASK_COUNT) {
        return;
    }
    if (sched32_tasks[sched32_current_id].state == SCHED32_STATE_RUNNING) {
        sched32_tasks[sched32_current_id].state = SCHED32_STATE_READY;
    }
    sched32_current_id = id;
    sched32_tasks[id].state = SCHED32_STATE_RUNNING;
    sched32_tasks[id].remaining = sched32_tasks[id].quantum;
    interrupt32_set_esp0(sched32_tasks[id].esp0);
}

void sched32_init(void) {
    uint8_t i;
    for (i = 0; i < SCHED32_TASK_COUNT; i++) {
        sched32_tasks[i].id = i;
        sched32_tasks[i].state = SCHED32_STATE_IDLE;
        sched32_tasks[i].priority = 0;
        sched32_tasks[i].eip = 0;
        sched32_tasks[i].esp = 0;
        sched32_tasks[i].ebp = 0;
        sched32_tasks[i].eflags = 0x00000202U;
        sched32_tasks[i].cr3 = 0;
        sched32_tasks[i].esp0 = 0;
        sched32_tasks[i].quantum = SCHED32_QUANTUM_DEFAULT;
        sched32_tasks[i].remaining = 0;
        sched32_tasks[i].wake_tick = 0;
        sched32_tasks[i].ticks = 0;
        sched32_tasks[i].preemptions = 0;
        sched32_tasks[i].sleeps = 0;
    }
    sched32_sleep_len = 0;
    sched32_ticks = 0;
    sched32_preempt_count = 0;
    sched32_current_id = 0;
    sched32_tasks[0].state = SCHED32_STATE_RUNNING;
    sched32_tasks[0].eip = 0xC0001000U;
    sched32_tasks[0].esp = 0xC00FF000U;
    sched32_tasks[0].ebp = 0xC00FF000U;
    sched32_tasks[0].eflags = 0x00000202U;
    sched32_tasks[0].cr3 = 0xC0000000U;
    sched32_tasks[0].esp0 = 0xC00FF000U;
    sched32_tasks[0].priority = 0;
    sched32_tasks[0].quantum = SCHED32_QUANTUM_DEFAULT;
    sched32_tasks[0].remaining = SCHED32_QUANTUM_DEFAULT;
    interrupt32_set_esp0(sched32_tasks[0].esp0);
    interrupt32_set_gate(SCHED32_TIMER_VECTOR, 0xC0002000U, 0x0008U,
                         interrupt32_type_attr(GATE32_KIND_INTERRUPT, 0U));
}

uint32_t sched32_tick_count(void) {
    return sched32_ticks;
}

uint8_t sched32_current(void) {
    return sched32_current_id;
}

uint8_t sched32_runnable_count(void) {
    uint8_t i;
    uint8_t n = 0;
    for (i = 0; i < SCHED32_TASK_COUNT; i++) {
        if (sched32_tasks[i].state == SCHED32_STATE_READY ||
            sched32_tasks[i].state == SCHED32_STATE_RUNNING) {
            n = (uint8_t)(n + 1U);
        }
    }
    return n;
}

uint8_t sched32_sleeping_count(void) {
    return sched32_sleep_len;
}

uint32_t sched32_preemptions(void) {
    return sched32_preempt_count;
}

const struct sched32_task *sched32_task(uint8_t id) {
    if (id >= SCHED32_TASK_COUNT) {
        return 0;
    }
    return &sched32_tasks[id];
}

int sched32_spawn(uint32_t eip, uint32_t esp, uint32_t cr3, uint8_t priority, uint32_t quantum) {
    uint8_t i;
    if (quantum == 0U) {
        quantum = SCHED32_QUANTUM_DEFAULT;
    }
    for (i = 0; i < SCHED32_TASK_COUNT; i++) {
        if (sched32_tasks[i].state == SCHED32_STATE_IDLE ||
            sched32_tasks[i].state == SCHED32_STATE_DONE) {
            sched32_tasks[i].state = SCHED32_STATE_READY;
            sched32_tasks[i].eip = eip;
            sched32_tasks[i].esp = esp;
            sched32_tasks[i].ebp = esp;
            sched32_tasks[i].eflags = 0x00000202U;
            sched32_tasks[i].cr3 = variant_page_align(cr3);
            sched32_tasks[i].esp0 = esp;
            sched32_tasks[i].priority = priority;
            sched32_tasks[i].quantum = quantum;
            sched32_tasks[i].remaining = quantum;
            sched32_tasks[i].wake_tick = 0;
            return (int)i;
        }
    }
    return -1;
}

int sched32_sleep(uint32_t ticks) {
    uint8_t next;
    if (ticks == 0U) {
        return 0;
    }
    if (sched32_sleep_len >= SCHED32_SLEEP_QUEUE) {
        return -1;
    }
    sched32_tasks[sched32_current_id].state = SCHED32_STATE_SLEEPING;
    sched32_tasks[sched32_current_id].wake_tick = sched32_ticks + ticks;
    sched32_tasks[sched32_current_id].sleeps =
        sched32_tasks[sched32_current_id].sleeps + 1U;
    sched32_sleep_queue_insert(sched32_current_id);
    next = sched32_pick_ready();
    if (next != 0xFFU) {
        sched32_switch_to(next);
    }
    return 0;
}

int sched32_yield(void) {
    uint8_t next = sched32_pick_ready();
    if (next != 0xFFU) {
        sched32_switch_to(next);
        return 1;
    }
    sched32_tasks[sched32_current_id].remaining = sched32_tasks[sched32_current_id].quantum;
    return 0;
}

void sched32_on_tick(void) {
    uint8_t next;
    sched32_ticks = sched32_ticks + 1U;
    if (sched32_tasks[sched32_current_id].state == SCHED32_STATE_RUNNING) {
        sched32_tasks[sched32_current_id].ticks =
            sched32_tasks[sched32_current_id].ticks + 1U;
        if (sched32_tasks[sched32_current_id].remaining > 0U) {
            sched32_tasks[sched32_current_id].remaining =
                sched32_tasks[sched32_current_id].remaining - 1U;
        }
    }
    sched32_wake_due();
    if (sched32_tasks[sched32_current_id].state != SCHED32_STATE_RUNNING ||
        sched32_tasks[sched32_current_id].remaining == 0U) {
        if (sched32_tasks[sched32_current_id].state == SCHED32_STATE_RUNNING) {
            sched32_tasks[sched32_current_id].state = SCHED32_STATE_READY;
        }
        next = sched32_pick_ready();
        if (next != 0xFFU && next != sched32_current_id) {
            sched32_preempt_count = sched32_preempt_count + 1U;
            sched32_tasks[sched32_current_id].preemptions =
                sched32_tasks[sched32_current_id].preemptions + 1U;
            sched32_switch_to(next);
        } else if (next == sched32_current_id ||
                   (next == 0xFFU &&
                    sched32_tasks[sched32_current_id].state == SCHED32_STATE_READY)) {
            if (sched32_tasks[sched32_current_id].state == SCHED32_STATE_READY ||
                sched32_tasks[sched32_current_id].state == SCHED32_STATE_RUNNING) {
                sched32_tasks[sched32_current_id].state = SCHED32_STATE_RUNNING;
                sched32_tasks[sched32_current_id].remaining =
                    sched32_tasks[sched32_current_id].quantum;
            }
        }
    }
}

int sched32_self_test(void) {
    int id;
    arch_descriptor_t gate;
    sched32_init();
    gate = interrupt32_get_gate(SCHED32_TIMER_VECTOR);
    if (!interrupt32_gate_is_interrupt(gate) || !interrupt32_gate_present(gate)) {
        return -1;
    }
    id = sched32_spawn(0xC0003000U, 0xC00FE000U, 0xC0000000U, 1U, 2U);
    if (id < 1) {
        return -1;
    }
    if (sched32_sleep(2U) != 0) {
        return -1;
    }
    if (sched32_sleeping_count() == 0U) {
        return -1;
    }
    sched32_on_tick();
    sched32_on_tick();
    if (sched32_tick_count() != 2U) {
        return -1;
    }
    if (sched32_task(0)->state == SCHED32_STATE_SLEEPING) {
        return -1;
    }
    (void)sched32_yield();
    return 0;
}
