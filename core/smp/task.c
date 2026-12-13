#include "internal.h"

int smp_select_cpu(uint32_t cpu_id) {
    uint32_t i;
    int found = -1;
    spinlock_acquire(&smp_table_lock);
    for (i = 0; i < smp_core_count; i++) {
        if (smp_core_table[i].cpu_id == cpu_id) {
            found = (int)i;
            break;
        }
    }
    if (found < 0) {
        spinlock_release(&smp_table_lock);
        return -1;
    }
    if (smp_core_table[found].state == CPU_STATE_OFFLINE || smp_core_table[found].state == CPU_STATE_HALTED) {
        spinlock_release(&smp_table_lock);
        return -1;
    }
    for (i = 0; i < smp_core_count; i++) {
        if (smp_core_table[i].cpu_id == smp_selected_cpu && !smp_core_table[i].is_bsp &&
            smp_core_table[i].state == CPU_STATE_RUNNING) {
            spinlock_acquire(&smp_cpu_locks[i]);
            smp_core_table[i].state = CPU_STATE_IDLE;
            smp_core_table[i].preemptions++;
            spinlock_release(&smp_cpu_locks[i]);
        }
    }
    spinlock_acquire(&smp_cpu_locks[found]);
    smp_selected_cpu = cpu_id;
    if (smp_dispatch_depth == 0) {
        set_executing_cpu(cpu_id);
    }
    smp_core_table[found].state = CPU_STATE_RUNNING;
    smp_core_table[found].ticks++;
    spinlock_release(&smp_cpu_locks[found]);
    spinlock_release(&smp_table_lock);
    return 0;
}

uint32_t smp_least_loaded_cpu(void) {
    uint32_t best;
    uint32_t best_queue = ~0U;
    uint64_t best_load = ~0ULL;
    int found = 0;
    uint32_t i;
    spinlock_acquire(&smp_table_lock);
    best = smp_selected_cpu;
    for (i = 0; i < smp_core_count; i++) {
        if (smp_core_table[i].state == CPU_STATE_OFFLINE || smp_core_table[i].state == CPU_STATE_HALTED) {
            continue;
        }
        if (!found || smp_core_table[i].tasks_dispatched < best_load ||
            (smp_core_table[i].tasks_dispatched == best_load && smp_core_table[i].queue_depth < best_queue)) {
            best = smp_core_table[i].cpu_id;
            best_load = smp_core_table[i].tasks_dispatched;
            best_queue = smp_core_table[i].queue_depth;
            found = 1;
        }
    }
    spinlock_release(&smp_table_lock);
    return best;
}

uint32_t smp_select_target_cpu(int prefer_ap) {
    uint32_t best = 0;
    uint32_t best_queue = ~0U;
    uint64_t best_load = ~0ULL;
    int found = 0;
    uint32_t i;
    if (prefer_ap) {
        spinlock_acquire(&smp_table_lock);
        for (i = 0; i < smp_core_count; i++) {
            if (smp_core_table[i].is_bsp) {
                continue;
            }
            if (smp_core_table[i].state == CPU_STATE_OFFLINE || smp_core_table[i].state == CPU_STATE_HALTED) {
                continue;
            }
            if (!found || smp_core_table[i].tasks_dispatched < best_load ||
                (smp_core_table[i].tasks_dispatched == best_load && smp_core_table[i].queue_depth < best_queue)) {
                best = smp_core_table[i].cpu_id;
                best_load = smp_core_table[i].tasks_dispatched;
                best_queue = smp_core_table[i].queue_depth;
                found = 1;
            }
        }
        spinlock_release(&smp_table_lock);
        if (found) {
            return best;
        }
    }
    return smp_least_loaded_cpu();
}

int smp_dispatch_task(uint32_t target_cpu, const char *cmd) {
    int idx;
    cpu_core_t *core;
    cpu_state_t prev;
    uint32_t spin;
    uint32_t generation;
    int rc;
    spinlock_acquire(&smp_table_lock);
    idx = smp_find_core_index_locked(target_cpu);
    if (idx < 0 || cmd == 0 || cmd[0] == '\0') {
        spinlock_release(&smp_table_lock);
        return -1;
    }
    core = &smp_core_table[idx];
    if (core->state == CPU_STATE_OFFLINE || core->state == CPU_STATE_HALTED) {
        spinlock_release(&smp_table_lock);
        return -1;
    }
    if (task_pending[idx] != 0U || task_busy[idx] != 0U) {
        spinlock_release(&smp_table_lock);
        return -1;
    }
    spinlock_acquire(&smp_cpu_locks[idx]);
    if (queue_push_locked(idx, cmd) != 0) {
        spinlock_release(&smp_cpu_locks[idx]);
        spinlock_release(&smp_table_lock);
        return -1;
    }
    task_generation[idx]++;
    if (task_generation[idx] == 0U) {
        task_generation[idx] = 1U;
    }
    generation = task_generation[idx];
    task_queued_generation[idx] = generation;
    task_cancel[idx] = 0;
    task_busy[idx] = core->is_bsp ? 0U : 1U;
    prev = core->state;
    if (!core->is_bsp && core->cpu_id != smp_selected_cpu && prev == CPU_STATE_RUNNING) {
        core->preemptions++;
    }
    core->state = CPU_STATE_RUNNING;
    core->exec_status = 1;
    core->tasks_dispatched++;
    core->ticks++;
    smp_text_copy(core->last_cmd, sizeof(core->last_cmd), cmd);
    spinlock_release(&smp_cpu_locks[idx]);
    if (core->is_bsp) {
        push_executing_cpu(core->cpu_id);
        spinlock_release(&smp_table_lock);
        rc = shell_execute_line(cmd);
        spinlock_acquire(&smp_table_lock);
        spinlock_acquire(&smp_cpu_locks[idx]);
        if (task_generation[idx] == generation) {
            core->last_status = rc;
            core->exec_status = 0;
            core->tasks_completed++;
            core->ticks++;
            core->state = CPU_STATE_RUNNING;
            queue_finish_locked(idx, generation);
            task_cancel[idx] = 0;
            task_busy[idx] = 0;
        }
        pop_executing_cpu();
        spinlock_release(&smp_cpu_locks[idx]);
        spinlock_release(&smp_table_lock);
        return rc;
    }
    smp_text_copy(task_command[idx], sizeof(task_command[idx]), cmd);
    task_status[idx] = -1;
    spinlock_release(&smp_table_lock);
    __atomic_store_n(&task_done[idx], 0U, __ATOMIC_RELEASE);
    __atomic_store_n(&task_pending[idx], 1U, __ATOMIC_RELEASE);
    for (spin = 0; spin < SMP_TASK_SPINS; spin++) {
        if (__atomic_load_n(&task_done[idx], __ATOMIC_ACQUIRE) != 0U) {
            rc = task_status[idx];
            flush_task_output(idx);
            spinlock_acquire(&smp_table_lock);
            spinlock_acquire(&smp_cpu_locks[idx]);
            core->last_status = rc;
            if (core->cpu_id != smp_selected_cpu) {
                core->state = (prev == CPU_STATE_HALTED) ? CPU_STATE_HALTED : CPU_STATE_IDLE;
            }
            core->exec_status = 0;
            if (task_generation[idx] == generation && queue_depth[idx] > 0U) {
                queue_finish_locked(idx, generation);
            }
            task_busy[idx] = 0;
            if (smp_dispatch_depth == 0) {
                set_dispatch_flag(0);
                set_executing_cpu(smp_selected_cpu);
            }
            spinlock_release(&smp_cpu_locks[idx]);
            spinlock_release(&smp_table_lock);
            if (task_cancel[idx] != 0U) {
                return -1;
            }
            return rc;
        }
        __asm__ volatile ("pause");
    }
    spinlock_acquire(&smp_table_lock);
    spinlock_acquire(&smp_cpu_locks[idx]);
    task_cancel[idx] = 1;
    core->last_status = -1;
    core->exec_status = 0;
    core->preemptions++;
    spinlock_release(&smp_cpu_locks[idx]);
    spinlock_release(&smp_table_lock);
    for (spin = 0; spin < SMP_TASK_SPINS / 4U; spin++) {
        if (__atomic_load_n(&task_done[idx], __ATOMIC_ACQUIRE) != 0U) {
            break;
        }
        __asm__ volatile ("pause");
    }
    spinlock_acquire(&smp_table_lock);
    spinlock_acquire(&smp_cpu_locks[idx]);
    if (__atomic_load_n(&task_done[idx], __ATOMIC_ACQUIRE) != 0U) {
        flush_task_output(idx);
        if (task_generation[idx] == generation) {
            queue_finish_locked(idx, generation);
        }
        task_pending[idx] = 0;
        task_busy[idx] = 0;
        task_cancel[idx] = 0;
        core->state = CPU_STATE_IDLE;
        if (smp_dispatch_depth == 0) {
            set_dispatch_flag(0);
            set_executing_cpu(smp_selected_cpu);
            exec_stack_depth = 0;
        }
    } else if (task_busy[idx] == 0U || started_flags[idx] == 0U) {
        if (task_generation[idx] == generation) {
            queue_drain_locked(idx);
        }
        task_pending[idx] = 0;
        task_busy[idx] = 0;
        task_cancel[idx] = 0;
        core->state = CPU_STATE_IDLE;
        core->exec_status = 0;
    } else {
        core->state = CPU_STATE_RUNNING;
        core->exec_status = 1;
    }
    spinlock_release(&smp_cpu_locks[idx]);
    spinlock_release(&smp_table_lock);
    return -1;
}

void smp_record_dispatch(uint32_t cpu_id) {
    int idx;
    spinlock_acquire(&smp_table_lock);
    idx = smp_find_core_index_locked(cpu_id);
    if (idx >= 0) {
        spinlock_acquire(&smp_cpu_locks[idx]);
        smp_core_table[idx].tasks_dispatched++;
        smp_core_table[idx].ticks++;
        spinlock_release(&smp_cpu_locks[idx]);
    }
    spinlock_release(&smp_table_lock);
}

void smp_note_command(uint32_t cpu_id, const char *cmd) {
    int idx;
    if (cmd == 0 || cmd[0] == '\0') {
        return;
    }
    spinlock_acquire(&smp_table_lock);
    idx = smp_find_core_index_locked(cpu_id);
    if (idx >= 0) {
        spinlock_acquire(&smp_cpu_locks[idx]);
        smp_text_copy(smp_core_table[idx].last_cmd, sizeof(smp_core_table[idx].last_cmd), cmd);
        if (smp_dispatch_flag) {
            smp_core_table[idx].exec_status = 1;
        }
        spinlock_release(&smp_cpu_locks[idx]);
    }
    spinlock_release(&smp_table_lock);
}
