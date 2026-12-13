#include "internal.h"

int sched_spawn(uint64_t rip, uint64_t rsp, uint32_t priority, uint64_t quantum, uint32_t cpu_affinity) {
    uint32_t i;
    if (quantum == 0ULL) {
        quantum = SCHED_QUANTUM_DEFAULT;
    }
    for (i = 0; i < SCHED_TASK_COUNT; i++) {
        if (sched_tasks[i].state == SCHED_STATE_IDLE) {
            sched_tasks[i].generation = sched_tasks[i].generation + 1U;
            sched_tasks[i].state = SCHED_STATE_CREATED;
            sched_tasks[i].rip = rip;
            sched_tasks[i].rsp = rsp;
            sched_tasks[i].rflags = 0x202ULL;
            sched_tasks[i].priority = priority;
            sched_tasks[i].quantum = quantum;
            sched_tasks[i].remaining = quantum;
            sched_tasks[i].cpu_affinity = cpu_affinity;
            sched_tasks[i].wake_tick = 0;
            sched_tasks[i].flags = 0;
            sched_tasks[i].parent = sched_current_id;
            sched_tasks[i].tid = i;
            sched_tasks[i].app_id = i;
            sched_tasks[i].pid = (sched_tasks[i].generation << 8) | i;
            sched_tasks[i].exit_code = 0;
            sched_tasks[i].waiter = 0xFFFFFFFFU;
            sched_tasks[i].stack_base = rsp == 0ULL ? 0x2000ULL : rsp;
            sched_tasks[i].stack_limit = 0x1000ULL;
            sched_tasks[i].canary = SCHED_STACK_CANARY;
            sched_tasks[i].state = SCHED_STATE_READY;
            return (int)i;
        }
    }
    return -1;
}

int sched_spawn_bg(uint64_t rip, uint64_t rsp, uint32_t priority, uint64_t quantum, uint32_t cpu_affinity) {
    int id = sched_spawn(rip, rsp, priority, quantum, cpu_affinity);
    if (id < 0) {
        return -1;
    }
    sched_tasks[id].flags = sched_tasks[id].flags | SCHED_FLAG_BG;
    return id;
}

uint32_t sched_blocked_count(void) {
    uint32_t i;
    uint32_t n = 0;
    for (i = 0; i < SCHED_TASK_COUNT; i++) {
        if (sched_tasks[i].state == SCHED_STATE_BLOCKED) {
            n = n + 1U;
        }
    }
    return n;
}

uint32_t sched_exited_count(void) {
    uint32_t i;
    uint32_t n = 0;
    for (i = 0; i < SCHED_TASK_COUNT; i++) {
        if (sched_tasks[i].state == SCHED_STATE_ZOMBIE ||
            sched_tasks[i].state == SCHED_STATE_DONE) {
            n = n + 1U;
        }
    }
    return n;
}

int sched_set_background(uint32_t id, uint32_t on) {
    if (id >= SCHED_TASK_COUNT) {
        return -1;
    }
    if (on) {
        sched_tasks[id].flags = sched_tasks[id].flags | SCHED_FLAG_BG;
    } else {
        sched_tasks[id].flags = sched_tasks[id].flags & ~SCHED_FLAG_BG;
    }
    return 0;
}

uint32_t sched_background(uint32_t id) {
    if (id >= SCHED_TASK_COUNT) {
        return 0;
    }
    return (sched_tasks[id].flags & SCHED_FLAG_BG) != 0U ? 1U : 0U;
}

int sched_stack_ok(uint32_t id) {
    if (id >= SCHED_TASK_COUNT) {
        return 0;
    }
    if (sched_tasks[id].canary != SCHED_STACK_CANARY) {
        return 0;
    }
    if (sched_tasks[id].rsp != 0ULL && sched_tasks[id].rsp < sched_tasks[id].stack_limit) {
        return 0;
    }
    return 1;
}

int sched_block(void) {
    uint32_t next;
    if (sched_tasks[sched_current_id].state != SCHED_STATE_RUNNING &&
        sched_tasks[sched_current_id].state != SCHED_STATE_READY) {
        return -1;
    }
    sched_tasks[sched_current_id].state = SCHED_STATE_BLOCKED;
    next = sched_pick_ready();
    if (next < SCHED_TASK_COUNT) {
        sched_switch_to(next);
    }
    return 0;
}

int sched_unblock(uint32_t id) {
    if (id >= SCHED_TASK_COUNT || sched_tasks[id].state != SCHED_STATE_BLOCKED) {
        return -1;
    }
    sched_tasks[id].state = SCHED_STATE_READY;
    sched_tasks[id].wakes = sched_tasks[id].wakes + 1ULL;
    return 0;
}

int sched_exit_slot(uint32_t id, uint32_t code) {
    uint32_t waiter;
    uint32_t next;
    if (id >= SCHED_TASK_COUNT || sched_tasks[id].state == SCHED_STATE_IDLE) {
        return -1;
    }
    sched_sleep_queue_remove_id(id);
    (void)sync_mutex_release_owner(id);
    (void)ipc_drop_sender(id);
    sched_tasks[id].exit_code = code;
    sched_tasks[id].state = SCHED_STATE_ZOMBIE;
    waiter = sched_tasks[id].waiter;
    if (waiter < SCHED_TASK_COUNT && sched_tasks[waiter].state == SCHED_STATE_BLOCKED) {
        (void)sched_unblock(waiter);
        sched_tasks[id].waiter = 0xFFFFFFFFU;
    }
    if (sched_current_id == id) {
        next = sched_pick_ready();
        if (next < SCHED_TASK_COUNT) {
            sched_switch_to(next);
        } else if (id != 0U) {
            sched_current_id = 0;
            if (sched_tasks[0].state != SCHED_STATE_ZOMBIE) {
                sched_tasks[0].state = SCHED_STATE_RUNNING;
            }
        }
    }
    return 0;
}

int sched_exit(uint32_t code) {
    return sched_exit_slot(sched_current_id, code);
}

int sched_wait(uint32_t id, uint32_t *code) {
    if (id >= SCHED_TASK_COUNT || id == sched_current_id) {
        return -1;
    }
    if (sched_tasks[id].state == SCHED_STATE_ZOMBIE ||
        sched_tasks[id].state == SCHED_STATE_DONE) {
        if (code) {
            *code = sched_tasks[id].exit_code;
        }
        return 0;
    }
    if (sched_tasks[id].state == SCHED_STATE_IDLE) {
        return -1;
    }
    if (sched_tasks[id].waiter < SCHED_TASK_COUNT &&
        sched_tasks[id].waiter != sched_current_id &&
        sched_tasks[sched_tasks[id].waiter].state == SCHED_STATE_BLOCKED) {
        return -1;
    }
    sched_tasks[id].waiter = sched_current_id;
    return sched_block();
}

int sched_reap(uint32_t id) {
    if (id >= SCHED_TASK_COUNT) {
        return -1;
    }
    if (sched_tasks[id].state != SCHED_STATE_ZOMBIE &&
        sched_tasks[id].state != SCHED_STATE_DONE) {
        return -1;
    }
    sched_tasks[id].state = SCHED_STATE_IDLE;
    sched_tasks[id].flags = 0;
    sched_tasks[id].waiter = 0xFFFFFFFFU;
    sched_tasks[id].generation = sched_tasks[id].generation + 1U;
    return 0;
}

int sched_sleep(uint64_t ticks) {
    uint32_t next;
    uint32_t cpu;
    if (ticks == 0ULL) {
        return 0;
    }
    if (sched_sleep_len >= SCHED_SLEEP_QUEUE) {
        return -1;
    }
    sched_tasks[sched_current_id].state = SCHED_STATE_SLEEPING;
    sched_tasks[sched_current_id].wake_tick = sched_ticks + ticks;
    sched_tasks[sched_current_id].sleeps =
        sched_tasks[sched_current_id].sleeps + 1ULL;
    sched_sleep_total = sched_sleep_total + 1ULL;
    cpu = smp_selected_cpu;
    if (cpu >= SMP_MAX_CPUS) {
        cpu = 0;
    }
    sched_cpus[cpu].sleeps = sched_cpus[cpu].sleeps + 1ULL;
    sched_sleep_queue_insert(sched_current_id);
    next = sched_pick_ready();
    if (next < SCHED_TASK_COUNT) {
        sched_switch_to(next);
    }
    return 0;
}

int sched_yield(void) {
    uint32_t next = sched_pick_ready();
    if (next < SCHED_TASK_COUNT) {
        sched_switch_to(next);
        return 1;
    }
    sched_tasks[sched_current_id].remaining = sched_tasks[sched_current_id].quantum;
    return 0;
}

int sched_self_test(void) {
    int id;
    sched_init();
    id = sched_spawn(0xffffffff80001000ULL, 0ULL, 1U, 2ULL, 0xFFFFFFFFU);
    if (id < 1) {
        return -1;
    }
    if (sched_sleep(2ULL) != 0) {
        return -1;
    }
    if (sched_sleeping_count() == 0U) {
        return -1;
    }
    sched_on_tick();
    sched_on_tick();
    if (sched_tick_count() != 2ULL) {
        return -1;
    }
    if (sched_task(0)->state == SCHED_STATE_SLEEPING) {
        return -1;
    }
    (void)sched_yield();
    {
        int bg = sched_spawn_bg(0xffffffff80001000ULL, 0x2000ULL, 1U, 2ULL, 0xFFFFFFFFU);
        uint32_t code = 0xFFFFFFFFU;
        if (bg < 1) {
            return -1;
        }
        if (sched_background((uint32_t)bg) != 1U || !sched_stack_ok((uint32_t)bg)) {
            return -1;
        }
        if (sched_exit_slot((uint32_t)bg, 17U) != 0) {
            return -1;
        }
        if (sched_wait((uint32_t)bg, &code) != 0 || code != 17U) {
            return -1;
        }
        if (sched_reap((uint32_t)bg) != 0) {
            return -1;
        }
    }
    return 0;
}
