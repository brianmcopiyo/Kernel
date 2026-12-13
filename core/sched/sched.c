#include "internal.h"

extern uint32_t smp_selected_cpu;

struct sched_task sched_tasks[SCHED_TASK_COUNT];
uint32_t sched_sleep_order[SCHED_SLEEP_QUEUE];
uint32_t sched_sleep_len = 0;
uint64_t sched_ticks = 0;
uint32_t sched_current_id = 0;
uint64_t sched_preempt_count = 0;
uint64_t sched_sleep_total = 0;
struct sched_cpu_stats sched_cpus[SMP_MAX_CPUS];

void sched_sleep_queue_insert(uint32_t id) {
    uint32_t i;
    uint32_t pos = sched_sleep_len;
    if (sched_sleep_len >= SCHED_SLEEP_QUEUE) {
        return;
    }
    for (i = 0; i < sched_sleep_len; i++) {
        if (sched_tasks[id].wake_tick < sched_tasks[sched_sleep_order[i]].wake_tick) {
            pos = i;
            break;
        }
    }
    for (i = sched_sleep_len; i > pos; i--) {
        sched_sleep_order[i] = sched_sleep_order[i - 1U];
    }
    sched_sleep_order[pos] = id;
    sched_sleep_len = sched_sleep_len + 1U;
}

void __attribute__((no_caller_saved_registers)) sched_sleep_queue_remove_at(uint32_t index) {
    uint32_t i;
    if (index >= sched_sleep_len) {
        return;
    }
    for (i = index; i + 1U < sched_sleep_len; i++) {
        sched_sleep_order[i] = sched_sleep_order[i + 1U];
    }
    sched_sleep_len = sched_sleep_len - 1U;
}

void sched_sleep_queue_remove_id(uint32_t id) {
    uint32_t i = 0;
    while (i < sched_sleep_len) {
        if (sched_sleep_order[i] == id) {
            sched_sleep_queue_remove_at(i);
        } else {
            i = i + 1U;
        }
    }
}

void __attribute__((no_caller_saved_registers)) sched_wake_due(void) {
    while (sched_sleep_len > 0U) {
        uint32_t id = sched_sleep_order[0];
        if (sched_tasks[id].wake_tick > sched_ticks) {
            break;
        }
        sched_tasks[id].state = SCHED_STATE_READY;
        sched_tasks[id].wake_tick = 0;
        sched_tasks[id].wakes = sched_tasks[id].wakes + 1U;
        sched_sleep_queue_remove_at(0);
    }
}

uint32_t __attribute__((no_caller_saved_registers)) sched_pick_ready(void) {
    uint32_t best = SCHED_TASK_COUNT;
    uint32_t best_pri = 0xFFFFFFFFU;
    uint32_t i;
    uint32_t cpu = smp_selected_cpu;
    if (cpu >= SMP_MAX_CPUS) {
        cpu = 0;
    }
    for (i = 0; i < SCHED_TASK_COUNT; i++) {
        if (sched_tasks[i].state != SCHED_STATE_READY) {
            continue;
        }
        if (sched_tasks[i].cpu_affinity != 0xFFFFFFFFU &&
            sched_tasks[i].cpu_affinity != cpu) {
            continue;
        }
        if (best == SCHED_TASK_COUNT || sched_tasks[i].priority < best_pri ||
            (sched_tasks[i].priority == best_pri && i < best)) {
            best = i;
            best_pri = sched_tasks[i].priority;
        }
    }
    if (best != SCHED_TASK_COUNT) {
        return best;
    }
    for (i = 0; i < SCHED_TASK_COUNT; i++) {
        if (sched_tasks[i].state == SCHED_STATE_READY) {
            return i;
        }
    }
    return SCHED_TASK_COUNT;
}

void __attribute__((no_caller_saved_registers)) sched_switch_to(uint32_t id) {
    uint32_t cpu;
    if (id >= SCHED_TASK_COUNT) {
        return;
    }
    if (sched_tasks[sched_current_id].state == SCHED_STATE_RUNNING) {
        sched_tasks[sched_current_id].state = SCHED_STATE_READY;
    }
    sched_current_id = id;
    sched_tasks[id].state = SCHED_STATE_RUNNING;
    sched_tasks[id].remaining = sched_tasks[id].quantum;
    cpu = smp_selected_cpu;
    if (cpu >= SMP_MAX_CPUS) {
        cpu = 0;
    }
    sched_tasks[id].cpu_owner = cpu;
}

void sched_init(void) {
    uint32_t i;
    for (i = 0; i < SCHED_TASK_COUNT; i++) {
        sched_tasks[i].id = i;
        sched_tasks[i].state = SCHED_STATE_IDLE;
        sched_tasks[i].priority = 0;
        sched_tasks[i].cpu_affinity = 0xFFFFFFFFU;
        sched_tasks[i].cpu_owner = 0;
        sched_tasks[i].rip = 0;
        sched_tasks[i].rsp = 0;
        sched_tasks[i].rflags = 0x202ULL;
        sched_tasks[i].quantum = SCHED_QUANTUM_DEFAULT;
        sched_tasks[i].remaining = 0;
        sched_tasks[i].wake_tick = 0;
        sched_tasks[i].ticks = 0;
        sched_tasks[i].preemptions = 0;
        sched_tasks[i].sleeps = 0;
        sched_tasks[i].wakes = 0;
        sched_tasks[i].pid = 0;
        sched_tasks[i].tid = i;
        sched_tasks[i].parent = 0;
        sched_tasks[i].app_id = 0;
        sched_tasks[i].flags = 0;
        sched_tasks[i].generation = 0;
        sched_tasks[i].exit_code = 0;
        sched_tasks[i].waiter = 0xFFFFFFFFU;
        sched_tasks[i].stack_base = 0;
        sched_tasks[i].stack_limit = 0;
        sched_tasks[i].canary = SCHED_STACK_CANARY;
    }
    for (i = 0; i < SMP_MAX_CPUS; i++) {
        sched_cpus[i].ticks = 0;
        sched_cpus[i].preemptions = 0;
        sched_cpus[i].sleeps = 0;
    }
    sched_sleep_len = 0;
    sched_ticks = 0;
    sched_preempt_count = 0;
    sched_sleep_total = 0;
    sched_current_id = 0;
    sched_tasks[0].state = SCHED_STATE_RUNNING;
    sched_tasks[0].rip = 0xffffffff80000000ULL;
    sched_tasks[0].rsp = 0;
    sched_tasks[0].rflags = 0x202ULL;
    sched_tasks[0].priority = 0;
    sched_tasks[0].quantum = SCHED_QUANTUM_DEFAULT;
    sched_tasks[0].remaining = SCHED_QUANTUM_DEFAULT;
    sched_tasks[0].cpu_owner = 0;
    sched_tasks[0].pid = 1;
    sched_tasks[0].tid = 0;
    sched_tasks[0].canary = SCHED_STACK_CANARY;
    sched_tasks[0].stack_limit = 0x1000ULL;
    sched_tasks[0].stack_base = 0x2000ULL;
}

void __attribute__((no_caller_saved_registers)) sched_on_tick(void) {
    uint32_t cpu = smp_selected_cpu;
    uint32_t next;
    if (cpu >= SMP_MAX_CPUS) {
        cpu = 0;
    }
    sched_ticks = sched_ticks + 1ULL;
    sched_cpus[cpu].ticks = sched_cpus[cpu].ticks + 1ULL;
    if (sched_tasks[sched_current_id].state == SCHED_STATE_RUNNING) {
        sched_tasks[sched_current_id].ticks =
            sched_tasks[sched_current_id].ticks + 1ULL;
        if (sched_tasks[sched_current_id].remaining > 0ULL) {
            sched_tasks[sched_current_id].remaining =
                sched_tasks[sched_current_id].remaining - 1ULL;
        }
    }
    sched_wake_due();
    if (sched_tasks[sched_current_id].state != SCHED_STATE_RUNNING ||
        sched_tasks[sched_current_id].remaining == 0ULL) {
        if (sched_tasks[sched_current_id].state == SCHED_STATE_RUNNING) {
            sched_tasks[sched_current_id].state = SCHED_STATE_READY;
        }
        next = sched_pick_ready();
        if (next < SCHED_TASK_COUNT && next != sched_current_id) {
            sched_preempt_count = sched_preempt_count + 1ULL;
            sched_tasks[sched_current_id].preemptions =
                sched_tasks[sched_current_id].preemptions + 1ULL;
            sched_cpus[cpu].preemptions = sched_cpus[cpu].preemptions + 1ULL;
            sched_switch_to(next);
        } else if (sched_tasks[sched_current_id].state == SCHED_STATE_READY ||
                   sched_tasks[sched_current_id].state == SCHED_STATE_RUNNING) {
            sched_tasks[sched_current_id].state = SCHED_STATE_RUNNING;
            sched_tasks[sched_current_id].remaining =
                sched_tasks[sched_current_id].quantum;
        }
    }
}

uint64_t sched_tick_count(void) {
    return sched_ticks;
}

uint32_t sched_current(void) {
    return sched_current_id;
}

uint32_t sched_runnable_count(void) {
    uint32_t i;
    uint32_t n = 0;
    for (i = 0; i < SCHED_TASK_COUNT; i++) {
        if (sched_tasks[i].state == SCHED_STATE_READY ||
            sched_tasks[i].state == SCHED_STATE_RUNNING) {
            n = n + 1U;
        }
    }
    return n;
}

uint32_t sched_sleeping_count(void) {
    return sched_sleep_len;
}

uint64_t sched_preemptions(void) {
    return sched_preempt_count;
}

uint64_t sched_sleeps_total(void) {
    return sched_sleep_total;
}

const struct sched_task *sched_task(uint32_t id) {
    if (id >= SCHED_TASK_COUNT) {
        return 0;
    }
    return &sched_tasks[id];
}

const struct sched_cpu_stats *sched_cpu_stats(uint32_t cpu) {
    if (cpu >= SMP_MAX_CPUS) {
        cpu = 0;
    }
    return &sched_cpus[cpu];
}

