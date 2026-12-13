#include "internal.h"

void smp_ap_entry(struct limine_mp_info *info) {
    int idx;
    if (info == 0) {
        for (;;) {
            __asm__ volatile ("hlt");
        }
    }
    idx = find_core_by_lapic(info->lapic_id);
    if (idx >= 0) {
        smp_lock_acquire_ordered(&smp_table_lock, &smp_cpu_locks[idx]);
        smp_core_table[idx].state = CPU_STATE_IDLE;
        smp_core_table[idx].exec_status = 0;
        started_flags[idx] = 1;
        smp_lock_release_ordered(&smp_cpu_locks[idx], &smp_table_lock);
    }
    for (;;) {
        if (idx >= 0 && task_pending[idx] != 0U) {
            uint32_t generation;
            char command_copy[SMP_TASK_CMD_CAP];
            int cancelled;
            smp_lock_acquire_ordered(&smp_table_lock, &smp_cpu_locks[idx]);
            generation = task_generation[idx];
            task_running_generation[idx] = generation;
            if (queue_depth[idx] > 0U) {
                smp_text_copy(command_copy, sizeof(command_copy), cpu_queues[idx][queue_head[idx]]);
            } else {
                smp_text_copy(command_copy, sizeof(command_copy), task_command[idx]);
            }
            smp_core_table[idx].state = CPU_STATE_RUNNING;
            smp_core_table[idx].exec_status = 1;
            smp_core_table[idx].ticks++;
            task_busy[idx] = 1;
            smp_lock_release_ordered(&smp_cpu_locks[idx], &smp_table_lock);
            smp_lock_acquire_ordered(&smp_table_lock, &smp_cpu_locks[idx]);
            {
                int is_bsp_core = smp_core_table[idx].is_bsp;
                int prior_fb;
                push_executing_cpu(smp_core_table[idx].cpu_id);
                smp_lock_release_ordered(&smp_cpu_locks[idx], &smp_table_lock);
                prior_fb = console_framebuffer_output();
                task_output_len[idx] = 0;
                task_output[idx][0] = '\0';
                if (!is_bsp_core) {
                    console_set_framebuffer_output(0);
                    task_output_idx = idx;
                    console_set_char_sink(ap_console_sink);
                }
                task_status[idx] = shell_execute_line(command_copy);
                if (!is_bsp_core) {
                    console_set_char_sink(0);
                    task_output_idx = -1;
                }
                console_set_framebuffer_output(prior_fb);
            }
            smp_lock_acquire_ordered(&smp_table_lock, &smp_cpu_locks[idx]);
            cancelled = task_cancel[idx] != 0U && task_running_generation[idx] == generation;
            if (task_running_generation[idx] == generation && task_generation[idx] == generation) {
                smp_core_table[idx].last_status = cancelled ? -1 : task_status[idx];
                smp_core_table[idx].exec_status = 0;
                if (!cancelled) {
                    smp_core_table[idx].tasks_completed++;
                    smp_core_table[idx].ticks++;
                }
                queue_finish_locked(idx, generation);
                task_cancel[idx] = 0;
                task_busy[idx] = 0;
                pop_executing_cpu();
                if (!smp_core_table[idx].is_bsp && smp_core_table[idx].cpu_id != smp_selected_cpu) {
                    smp_core_table[idx].state = CPU_STATE_IDLE;
                    smp_core_table[idx].preemptions++;
                }
                task_pending[idx] = 0;
            } else if (task_running_generation[idx] == generation) {
                queue_finish_locked(idx, generation);
                task_busy[idx] = 0;
                task_pending[idx] = 0;
                pop_executing_cpu();
            }
            smp_lock_release_ordered(&smp_cpu_locks[idx], &smp_table_lock);
            __atomic_store_n(&task_done[idx], 1U, __ATOMIC_RELEASE);
        }
        __asm__ volatile ("pause");
    }
}

__attribute__((naked))
void smp_ap_bootstrap(void) {
    __asm__ volatile (
        "mov 24(%rdi), %rsp\n"
        "and $-16, %rsp\n"
        "call smp_ap_entry\n"
        "1:\n"
        "hlt\n"
        "jmp 1b\n"
    );
}

void register_core(uint32_t cpu_id, uint32_t lapic_id, int is_bsp, cpu_state_t state) {
    cpu_core_t *core;
    uint32_t i;
    if (smp_core_count >= SMP_MAX_CPUS) {
        return;
    }
    for (i = 0; i < smp_core_count; i++) {
        if (smp_core_table[i].lapic_id == lapic_id) {
            return;
        }
    }
    core = &smp_core_table[smp_core_count];
    core->cpu_id = cpu_id;
    core->lapic_id = lapic_id;
    core->is_bsp = is_bsp ? 1 : 0;
    core->state = state;
    core->ticks = 0;
    core->preemptions = 0;
    core->tasks_dispatched = 0;
    core->tasks_completed = 0;
    core->last_status = 0;
    core->exec_status = is_bsp ? 1 : 0;
    core->queue_depth = 0;
    core->last_cmd[0] = '\0';
    for (uint32_t q = 0; q < SMP_QUEUE_CAP; q++) {
        core->queue[q][0] = '\0';
        cpu_queues[smp_core_count][q][0] = '\0';
    }
    started_flags[smp_core_count] = is_bsp ? 1U : 0U;
    task_pending[smp_core_count] = 0;
    task_done[smp_core_count] = 0;
    task_status[smp_core_count] = 0;
    task_command[smp_core_count][0] = '\0';
    task_cancel[smp_core_count] = 0;
    task_generation[smp_core_count] = 0;
    task_running_generation[smp_core_count] = 0;
    task_busy[smp_core_count] = 0;
    task_queued_generation[smp_core_count] = 0;
    task_output_len[smp_core_count] = 0;
    task_output[smp_core_count][0] = '\0';
    queue_head[smp_core_count] = 0;
    queue_tail[smp_core_count] = 0;
    queue_depth[smp_core_count] = 0;
    spinlock_init(&smp_cpu_locks[smp_core_count]);
    smp_core_count++;
}

void start_application_processor(uint32_t idx, struct limine_mp_info *info) {
    void *stack_phys;
    uint64_t stack_top;
    uint32_t spin;
    if (info == 0 || idx >= smp_core_count || idx >= SMP_MAX_CPUS) {
        return;
    }
    stack_phys = pmm_alloc_pages(SMP_STACK_PAGES);
    if (stack_phys == 0) {
        smp_core_table[idx].state = CPU_STATE_HALTED;
        return;
    }
    stack_top = (uint64_t)(uintptr_t)vmm_phys_to_virt((uint64_t)(uintptr_t)stack_phys);
    if (stack_top > ~0ULL - ((uint64_t)SMP_STACK_PAGES * 4096ULL)) {
        smp_core_table[idx].state = CPU_STATE_HALTED;
        return;
    }
    stack_top += (uint64_t)SMP_STACK_PAGES * 4096ULL;
    info->extra_argument = stack_top;
    smp_core_table[idx].state = CPU_STATE_OFFLINE;
    started_flags[idx] = 0;
    __atomic_store_n(&info->goto_address, (limine_goto_address)(void *)smp_ap_bootstrap, __ATOMIC_SEQ_CST);
    for (spin = 0; spin < SMP_START_SPINS; spin++) {
        if (started_flags[idx] != 0U) {
            smp_core_table[idx].state = CPU_STATE_IDLE;
            return;
        }
        __asm__ volatile ("pause");
    }
    smp_core_table[idx].state = CPU_STATE_HALTED;
}

void smp_dispatch_init(void) {
    struct limine_mp_response *response;
    uint32_t i;
    if (smp_ready) {
        return;
    }
    spinlock_init(&smp_table_lock);
    smp_core_count = 0;
    smp_selected_cpu = 0;
    smp_dispatch_depth = 0;
    response = smp_request.response;
    if (response != 0 && response->cpus != 0 && response->cpu_count > 0) {
        for (i = 0; i < response->cpu_count && smp_core_count < SMP_MAX_CPUS; i++) {
            struct limine_mp_info *info = response->cpus[i];
            int is_bsp;
            if (info == 0) {
                continue;
            }
            is_bsp = (info->lapic_id == response->bsp_lapic_id) ? 1 : 0;
            register_core(smp_core_count, info->lapic_id, is_bsp, is_bsp ? CPU_STATE_RUNNING : CPU_STATE_OFFLINE);
        }
        for (i = 0; i < response->cpu_count && i < smp_core_count; i++) {
            struct limine_mp_info *info = response->cpus[i];
            if (info == 0 || smp_core_table[i].is_bsp) {
                continue;
            }
            start_application_processor(i, info);
        }
    }
    if (smp_core_count == 0) {
        register_core(0, 0, 1, CPU_STATE_RUNNING);
    }
    smp_selected_cpu = 0;
    for (i = 0; i < smp_core_count; i++) {
        if (smp_core_table[i].is_bsp) {
            smp_selected_cpu = smp_core_table[i].cpu_id;
            smp_core_table[i].state = CPU_STATE_RUNNING;
            break;
        }
    }
    set_executing_cpu(smp_selected_cpu);
    set_dispatch_flag(0);
    exec_stack_depth = 0;
    smp_ready = 1;
}
