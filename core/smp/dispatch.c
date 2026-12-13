#include "dispatch.h"
#include "../../drivers/console/console.h"
#include "lock.h"
#include "../shell.h"
#include "../../boot/requests.h"
#include "../../mm/pmm.h"
#include "../../mm/vmm.h"

#define SMP_STACK_PAGES 16U
#define SMP_START_SPINS 2000000U
#define SMP_TASK_SPINS 400000000U

spinlock_t smp_table_lock;
spinlock_t smp_cpu_locks[SMP_MAX_CPUS];
cpu_core_t smp_core_table[SMP_MAX_CPUS];
uint32_t smp_core_count = 0;
uint32_t smp_selected_cpu = 0;
volatile uint32_t smp_executing_cpu_id = 0;
volatile int smp_dispatch_flag = 0;
volatile int smp_dispatch_depth = 0;

static volatile uint32_t started_flags[SMP_MAX_CPUS];
static volatile uint32_t task_pending[SMP_MAX_CPUS];
static volatile uint32_t task_done[SMP_MAX_CPUS];
static volatile int task_status[SMP_MAX_CPUS];
static char task_command[SMP_MAX_CPUS][SMP_TASK_CMD_CAP];
static char cpu_queues[SMP_MAX_CPUS][SMP_QUEUE_CAP][SMP_TASK_CMD_CAP];
static uint32_t queue_head[SMP_MAX_CPUS];
static uint32_t queue_tail[SMP_MAX_CPUS];
static uint32_t queue_depth[SMP_MAX_CPUS];
static volatile uint32_t task_cancel[SMP_MAX_CPUS];
static volatile uint32_t task_generation[SMP_MAX_CPUS];
static volatile uint32_t task_running_generation[SMP_MAX_CPUS];
static volatile uint32_t task_busy[SMP_MAX_CPUS];
static volatile uint32_t task_queued_generation[SMP_MAX_CPUS];
static volatile uint32_t exec_stack[8];
static volatile uint32_t exec_stack_depth = 0;
static int smp_ready = 0;
#define SMP_TASK_OUT_CAP 512U
static char task_output[SMP_MAX_CPUS][SMP_TASK_OUT_CAP];
static volatile uint32_t task_output_len[SMP_MAX_CPUS];
static volatile int task_output_idx = -1;

static void ap_console_sink(char c) {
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

static void flush_task_output(int idx) {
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

static void set_executing_cpu(uint32_t cpu_id) {
    __atomic_store_n(&smp_executing_cpu_id, cpu_id, __ATOMIC_RELEASE);
}

static void set_dispatch_flag(int active) {
    __atomic_store_n(&smp_dispatch_flag, active ? 1 : 0, __ATOMIC_RELEASE);
}

static void push_executing_cpu(uint32_t next_cpu) {
    if (exec_stack_depth < 8U) {
        exec_stack[exec_stack_depth++] = smp_executing_cpu_id;
    }
    set_executing_cpu(next_cpu);
    set_dispatch_flag(1);
    smp_dispatch_depth++;
}

static void pop_executing_cpu(void) {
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

static int queue_push_locked(int idx, const char *cmd) {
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

static void queue_pop_locked(int idx) {
    if (idx < 0 || queue_depth[idx] == 0U) {
        return;
    }
    cpu_queues[idx][queue_head[idx]][0] = '\0';
    smp_core_table[idx].queue[queue_head[idx]][0] = '\0';
    queue_head[idx] = (queue_head[idx] + 1U) % SMP_QUEUE_CAP;
    queue_depth[idx]--;
    smp_core_table[idx].queue_depth = queue_depth[idx];
}

static void queue_drain_locked(int idx) {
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

static void queue_finish_locked(int idx, uint32_t generation) {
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

static int find_core_by_lapic(uint32_t lapic_id) {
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

static void register_core(uint32_t cpu_id, uint32_t lapic_id, int is_bsp, cpu_state_t state) {
    cpu_core_t *core;
    if (smp_core_count >= SMP_MAX_CPUS) {
        return;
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

static void start_application_processor(uint32_t idx, struct limine_mp_info *info) {
    void *stack_phys;
    uint64_t stack_top;
    uint32_t spin;
    if (info == 0 || idx >= smp_core_count) {
        return;
    }
    stack_phys = pmm_alloc_pages(SMP_STACK_PAGES);
    if (stack_phys == 0) {
        smp_core_table[idx].state = CPU_STATE_HALTED;
        return;
    }
    stack_top = (uint64_t)(uintptr_t)vmm_phys_to_virt((uint64_t)(uintptr_t)stack_phys);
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
