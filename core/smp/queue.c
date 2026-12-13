#include "internal.h"

void ap_console_sink(char c) {
    int idx = task_output_idx;
    uint32_t len;
    if (idx < 0 || (uint32_t)idx >= SMP_MAX_CPUS) {
        return;
    }
    len = task_output_len[idx];
    if (len + 1U < SMP_TASK_OUT_CAP) {
        task_output[idx][len] = c;
        task_output_len[idx] = len + 1U;
    }
}

void flush_task_output(int idx) {
    uint32_t len;
    uint32_t i;
    if (idx < 0 || (uint32_t)idx >= SMP_MAX_CPUS) {
        return;
    }
    len = task_output_len[idx];
    for (i = 0; i < len; i++) {
        console_putc(task_output[idx][i]);
    }
    task_output_len[idx] = 0;
    task_output[idx][0] = '\0';
}

uint32_t smp_lock_current_owner(void) {
    if (__atomic_load_n(&smp_dispatch_flag, __ATOMIC_ACQUIRE)) {
        return 0x10000U + __atomic_load_n(&smp_executing_cpu_id, __ATOMIC_ACQUIRE) + 1U;
    }
    return smp_selected_cpu + 1U;
}

void set_executing_cpu(uint32_t cpu_id) {
    __atomic_store_n(&smp_executing_cpu_id, cpu_id, __ATOMIC_RELEASE);
}

void set_dispatch_flag(int active) {
    __atomic_store_n(&smp_dispatch_flag, active ? 1 : 0, __ATOMIC_RELEASE);
}

void push_executing_cpu(uint32_t next_cpu) {
    if (exec_stack_depth < 8U) {
        exec_stack[exec_stack_depth++] = smp_executing_cpu_id;
    }
    set_executing_cpu(next_cpu);
    set_dispatch_flag(1);
    smp_dispatch_depth++;
}

void pop_executing_cpu(void) {
    if (smp_dispatch_depth > 0) {
        smp_dispatch_depth--;
    }
    if (exec_stack_depth > 0U) {
        set_executing_cpu(exec_stack[--exec_stack_depth]);
    } else {
        set_executing_cpu(smp_selected_cpu);
    }
    set_dispatch_flag(smp_dispatch_depth > 0 ? 1 : 0);
    if (smp_dispatch_depth == 0) {
        set_executing_cpu(smp_selected_cpu);
        exec_stack_depth = 0;
    }
}

void smp_text_copy(char *dst, size_t cap, const char *src) {
    size_t i = 0;
    if (dst == 0 || cap == 0) {
        return;
    }
    if (src != 0) {
        while (i + 1 < cap && src[i]) {
            dst[i] = src[i];
            i++;
        }
    }
    dst[i] = '\0';
}

int smp_find_core_index_locked(uint32_t cpu_id) {
    uint32_t i;
    for (i = 0; i < smp_core_count; i++) {
        if (smp_core_table[i].cpu_id == cpu_id) {
            return (int)i;
        }
    }
    return -1;
}

int smp_find_core_index(uint32_t cpu_id) {
    int idx;
    spinlock_acquire(&smp_table_lock);
    idx = smp_find_core_index_locked(cpu_id);
    spinlock_release(&smp_table_lock);
    return idx;
}

int queue_push_locked(int idx, const char *cmd) {
    uint32_t slot;
    if (idx < 0 || cmd == 0 || queue_depth[idx] >= SMP_QUEUE_CAP) {
        return -1;
    }
    slot = queue_tail[idx];
    smp_text_copy(cpu_queues[idx][slot], SMP_TASK_CMD_CAP, cmd);
    smp_text_copy(smp_core_table[idx].queue[slot], SMP_TASK_CMD_CAP, cmd);
    queue_tail[idx] = (slot + 1U) % SMP_QUEUE_CAP;
    queue_depth[idx]++;
    smp_core_table[idx].queue_depth = queue_depth[idx];
    return 0;
}

void queue_pop_locked(int idx) {
    if (idx < 0 || queue_depth[idx] == 0U) {
        return;
    }
    cpu_queues[idx][queue_head[idx]][0] = '\0';
    smp_core_table[idx].queue[queue_head[idx]][0] = '\0';
    queue_head[idx] = (queue_head[idx] + 1U) % SMP_QUEUE_CAP;
    queue_depth[idx]--;
    smp_core_table[idx].queue_depth = queue_depth[idx];
}

void queue_drain_locked(int idx) {
    if (idx < 0) {
        return;
    }
    while (queue_depth[idx] > 0U) {
        queue_pop_locked(idx);
    }
    queue_head[idx] = 0;
    queue_tail[idx] = 0;
    smp_core_table[idx].queue_depth = 0;
}

void queue_finish_locked(int idx, uint32_t generation) {
    if (idx < 0) {
        return;
    }
    if (task_queued_generation[idx] != generation) {
        return;
    }
    if (queue_depth[idx] > 0U) {
        queue_pop_locked(idx);
    }
    if (queue_depth[idx] > 0U && task_busy[idx] == 0U) {
        queue_drain_locked(idx);
    }
}

int find_core_by_lapic(uint32_t lapic_id) {
    int found = -1;
    spinlock_acquire(&smp_table_lock);
    for (uint32_t i = 0; i < smp_core_count; i++) {
        if (smp_core_table[i].lapic_id == lapic_id) {
            found = (int)i;
            break;
        }
    }
    spinlock_release(&smp_table_lock);
    return found;
}
