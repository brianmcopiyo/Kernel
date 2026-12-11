#include "smp.h"
#include "shell.h"
#include "../boot/requests.h"
#include "../mm/pmm.h"
#include "../mm/vmm.h"

#define SMP_STACK_PAGES 16U
#define SMP_START_SPINS 2000000U
#define SMP_TASK_SPINS 400000000U

static spinlock_t smp_lock;
static spinlock_t cpu_locks[SMP_MAX_CPUS];
static cpu_core_t core_table[SMP_MAX_CPUS];
static uint32_t core_count = 0;
static uint32_t selected_cpu = 0;
static volatile uint32_t started_flags[SMP_MAX_CPUS];
static volatile uint32_t task_pending[SMP_MAX_CPUS];
static volatile uint32_t task_done[SMP_MAX_CPUS];
static volatile int task_status[SMP_MAX_CPUS];
static char task_command[SMP_MAX_CPUS][SMP_TASK_CMD_CAP];
static char cpu_queues[SMP_MAX_CPUS][SMP_QUEUE_CAP][SMP_TASK_CMD_CAP];
static uint32_t queue_head[SMP_MAX_CPUS];
static uint32_t queue_tail[SMP_MAX_CPUS];
static uint32_t queue_depth[SMP_MAX_CPUS];
static volatile uint32_t executing_cpu = 0;
static volatile int dispatch_active = 0;
static volatile int dispatch_depth = 0;
static volatile uint32_t task_cancel[SMP_MAX_CPUS];
static volatile uint32_t task_generation[SMP_MAX_CPUS];
static volatile uint32_t task_running_generation[SMP_MAX_CPUS];
static volatile uint32_t task_busy[SMP_MAX_CPUS];
static int smp_ready = 0;

static void text_copy(char *dst, size_t cap, const char *src);

static uint32_t current_lock_owner(void) {
    if (dispatch_active) {
        return 0x10000U + executing_cpu + 1U;
    }
    return selected_cpu + 1U;
}

void spinlock_init(spinlock_t *lock) {
    if (lock == 0) {
        return;
    }
    lock->locked = 0;
    lock->owner = 0;
    lock->depth = 0;
}

void spinlock_acquire(spinlock_t *lock) {
    uint32_t me;
    if (lock == 0) {
        return;
    }
    me = current_lock_owner();
    if (me == 0U) {
        me = 1U;
    }
    if (lock->locked != 0U && lock->owner == me && lock->depth > 0U) {
        lock->depth++;
        return;
    }
    while (__atomic_test_and_set(&lock->locked, __ATOMIC_ACQUIRE)) {
        if (lock->owner == me && lock->depth > 0U) {
            lock->depth++;
            return;
        }
        __asm__ volatile ("pause");
    }
    lock->owner = me;
    lock->depth = 1;
}

void spinlock_release(spinlock_t *lock) {
    if (lock == 0 || lock->locked == 0U) {
        return;
    }
    if (lock->depth > 1U) {
        lock->depth--;
        return;
    }
    lock->depth = 0;
    lock->owner = 0;
    __atomic_clear(&lock->locked, __ATOMIC_RELEASE);
}

static int find_core_idx_locked(uint32_t cpu_id) {
    uint32_t i;
    for (i = 0; i < core_count; i++) {
        if (core_table[i].cpu_id == cpu_id) {
            return (int)i;
        }
    }
    return -1;
}

static int queue_push_locked(int idx, const char *cmd) {
    uint32_t slot;
    if (idx < 0 || cmd == 0 || queue_depth[idx] >= SMP_QUEUE_CAP) {
        return -1;
    }
    slot = queue_tail[idx];
    text_copy(cpu_queues[idx][slot], SMP_TASK_CMD_CAP, cmd);
    text_copy(core_table[idx].queue[slot], SMP_TASK_CMD_CAP, cmd);
    queue_tail[idx] = (slot + 1U) % SMP_QUEUE_CAP;
    queue_depth[idx]++;
    core_table[idx].queue_depth = queue_depth[idx];
    return 0;
}

static void queue_pop_locked(int idx) {
    if (idx < 0 || queue_depth[idx] == 0U) {
        return;
    }
    cpu_queues[idx][queue_head[idx]][0] = '\0';
    core_table[idx].queue[queue_head[idx]][0] = '\0';
    queue_head[idx] = (queue_head[idx] + 1U) % SMP_QUEUE_CAP;
    queue_depth[idx]--;
    core_table[idx].queue_depth = queue_depth[idx];
}

static int text_equal(const char *a, const char *b) {
    size_t i = 0;
    if (a == 0 || b == 0) {
        return 0;
    }
    while (a[i] && b[i]) {
        if (a[i] != b[i]) {
            return 0;
        }
        i++;
    }
    return a[i] == b[i];
}

static int text_starts(const char *s, const char *p) {
    size_t i = 0;
    if (s == 0 || p == 0) {
        return 0;
    }
    while (p[i]) {
        if (s[i] != p[i]) {
            return 0;
        }
        i++;
    }
    return 1;
}

static void text_copy(char *dst, size_t cap, const char *src) {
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

static int find_core_idx(uint32_t cpu_id) {
    int idx;
    spinlock_acquire(&smp_lock);
    idx = find_core_idx_locked(cpu_id);
    spinlock_release(&smp_lock);
    return idx;
}

static uint32_t parse_u32(const char *s) {
    uint32_t v = 0;
    if (s == 0) {
        return 0;
    }
    while (*s == ' ') {
        s++;
    }
    while (*s >= '0' && *s <= '9') {
        v = v * 10U + (uint32_t)(*s - '0');
        s++;
    }
    return v;
}

static void emit_amber(const char *s) {
    if (!shell_is_capturing()) {
        shell_emit_raw_puts("\x1b[38;2;210;153;34m");
    }
    shell_emit_raw_puts(s);
}

static void emit_green(const char *s) {
    if (!shell_is_capturing()) {
        shell_emit_raw_puts("\x1b[38;2;126;231;135m");
    }
    shell_emit_raw_puts(s);
}

static void emit_green_u64(uint64_t v) {
    if (!shell_is_capturing()) {
        shell_emit_raw_puts("\x1b[38;2;126;231;135m");
    }
    shell_emit_raw_put_dec(v);
}

static void emit_newline(void) {
    shell_emit_raw_putc('\n');
}

static const char *state_name(cpu_state_t st) {
    if (st == CPU_STATE_RUNNING) {
        return "running";
    }
    if (st == CPU_STATE_IDLE) {
        return "idle";
    }
    if (st == CPU_STATE_HALTED) {
        return "halted";
    }
    return "offline";
}

static int find_core_by_lapic(uint32_t lapic_id) {
    for (uint32_t i = 0; i < core_count; i++) {
        if (core_table[i].lapic_id == lapic_id) {
            return (int)i;
        }
    }
    return -1;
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
        spinlock_acquire(&smp_lock);
        spinlock_acquire(&cpu_locks[idx]);
        core_table[idx].state = CPU_STATE_IDLE;
        core_table[idx].exec_status = 0;
        started_flags[idx] = 1;
        spinlock_release(&cpu_locks[idx]);
        spinlock_release(&smp_lock);
    }
    for (;;) {
        if (idx >= 0 && task_pending[idx] != 0U) {
            uint32_t generation;
            char command_copy[SMP_TASK_CMD_CAP];
            int cancelled;
            spinlock_acquire(&smp_lock);
            spinlock_acquire(&cpu_locks[idx]);
            generation = task_generation[idx];
            task_running_generation[idx] = generation;
            if (queue_depth[idx] > 0U) {
                text_copy(command_copy, sizeof(command_copy), cpu_queues[idx][queue_head[idx]]);
            } else {
                text_copy(command_copy, sizeof(command_copy), task_command[idx]);
            }
            core_table[idx].state = CPU_STATE_RUNNING;
            core_table[idx].exec_status = 1;
            core_table[idx].ticks++;
            task_busy[idx] = 1;
            spinlock_release(&cpu_locks[idx]);
            spinlock_release(&smp_lock);
            executing_cpu = core_table[idx].cpu_id;
            dispatch_active = 1;
            dispatch_depth++;
            task_status[idx] = shell_execute_line(command_copy);
            spinlock_acquire(&smp_lock);
            spinlock_acquire(&cpu_locks[idx]);
            cancelled = task_cancel[idx] != 0U && task_running_generation[idx] == generation;
            if (task_running_generation[idx] == generation) {
                core_table[idx].last_status = cancelled ? -1 : task_status[idx];
                core_table[idx].exec_status = 0;
                if (!cancelled) {
                    core_table[idx].tasks_completed++;
                    core_table[idx].ticks++;
                }
                queue_pop_locked(idx);
                task_cancel[idx] = 0;
                task_busy[idx] = 0;
                if (dispatch_depth > 0) {
                    dispatch_depth--;
                }
                dispatch_active = dispatch_depth > 0 ? 1 : 0;
                if (dispatch_depth == 0) {
                    executing_cpu = selected_cpu;
                }
                if (!core_table[idx].is_bsp && core_table[idx].cpu_id != selected_cpu) {
                    core_table[idx].state = CPU_STATE_IDLE;
                    core_table[idx].preemptions++;
                }
            }
            spinlock_release(&cpu_locks[idx]);
            spinlock_release(&smp_lock);
            task_pending[idx] = 0;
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
    if (core_count >= SMP_MAX_CPUS) {
        return;
    }
    core = &core_table[core_count];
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
        cpu_queues[core_count][q][0] = '\0';
    }
    started_flags[core_count] = is_bsp ? 1U : 0U;
    task_pending[core_count] = 0;
    task_done[core_count] = 0;
    task_status[core_count] = 0;
    task_command[core_count][0] = '\0';
    task_cancel[core_count] = 0;
    task_generation[core_count] = 0;
    task_running_generation[core_count] = 0;
    task_busy[core_count] = 0;
    queue_head[core_count] = 0;
    queue_tail[core_count] = 0;
    queue_depth[core_count] = 0;
    spinlock_init(&cpu_locks[core_count]);
    core_count++;
}

static void start_application_processor(uint32_t idx, struct limine_mp_info *info) {
    void *stack_phys;
    uint64_t stack_top;
    uint32_t spin;
    if (info == 0 || idx >= core_count) {
        return;
    }
    stack_phys = pmm_alloc_pages(SMP_STACK_PAGES);
    if (stack_phys == 0) {
        core_table[idx].state = CPU_STATE_HALTED;
        return;
    }
    stack_top = (uint64_t)(uintptr_t)vmm_phys_to_virt((uint64_t)(uintptr_t)stack_phys);
    stack_top += (uint64_t)SMP_STACK_PAGES * 4096ULL;
    info->extra_argument = stack_top;
    core_table[idx].state = CPU_STATE_OFFLINE;
    started_flags[idx] = 0;
    __atomic_store_n(&info->goto_address, smp_ap_bootstrap, __ATOMIC_SEQ_CST);
    for (spin = 0; spin < SMP_START_SPINS; spin++) {
        if (started_flags[idx] != 0U) {
            core_table[idx].state = CPU_STATE_IDLE;
            return;
        }
        __asm__ volatile ("pause");
    }
    core_table[idx].state = CPU_STATE_HALTED;
}

void smp_init(void) {
    struct limine_mp_response *response;
    uint32_t i;
    if (smp_ready) {
        return;
    }
    spinlock_init(&smp_lock);
    core_count = 0;
    selected_cpu = 0;
    dispatch_depth = 0;
    response = smp_request.response;
    if (response != 0 && response->cpus != 0 && response->cpu_count > 0) {
        for (i = 0; i < response->cpu_count && core_count < SMP_MAX_CPUS; i++) {
            struct limine_mp_info *info = response->cpus[i];
            int is_bsp;
            if (info == 0) {
                continue;
            }
            is_bsp = (info->lapic_id == response->bsp_lapic_id) ? 1 : 0;
            register_core(core_count, info->lapic_id, is_bsp, is_bsp ? CPU_STATE_RUNNING : CPU_STATE_OFFLINE);
        }
        for (i = 0; i < response->cpu_count && i < core_count; i++) {
            struct limine_mp_info *info = response->cpus[i];
            if (info == 0 || core_table[i].is_bsp) {
                continue;
            }
            start_application_processor(i, info);
        }
    }
    if (core_count == 0) {
        register_core(0, 0, 1, CPU_STATE_RUNNING);
    }
    selected_cpu = 0;
    for (i = 0; i < core_count; i++) {
        if (core_table[i].is_bsp) {
            selected_cpu = core_table[i].cpu_id;
            core_table[i].state = CPU_STATE_RUNNING;
            break;
        }
    }
    executing_cpu = selected_cpu;
    dispatch_active = 0;
    smp_ready = 1;
}

uint32_t smp_cpu_count(void) {
    uint32_t n;
    spinlock_acquire(&smp_lock);
    n = core_count;
    spinlock_release(&smp_lock);
    return n;
}

uint32_t smp_current_cpu(void) {
    uint32_t id;
    spinlock_acquire(&smp_lock);
    id = selected_cpu;
    spinlock_release(&smp_lock);
    return id;
}

int smp_select_cpu(uint32_t cpu_id) {
    uint32_t i;
    int found = -1;
    spinlock_acquire(&smp_lock);
    for (i = 0; i < core_count; i++) {
        if (core_table[i].cpu_id == cpu_id) {
            found = (int)i;
            break;
        }
    }
    if (found < 0) {
        spinlock_release(&smp_lock);
        return -1;
    }
    if (core_table[found].state == CPU_STATE_OFFLINE || core_table[found].state == CPU_STATE_HALTED) {
        spinlock_release(&smp_lock);
        return -1;
    }
    for (i = 0; i < core_count; i++) {
        if (core_table[i].cpu_id == selected_cpu && !core_table[i].is_bsp &&
            core_table[i].state == CPU_STATE_RUNNING) {
            spinlock_acquire(&cpu_locks[i]);
            core_table[i].state = CPU_STATE_IDLE;
            core_table[i].preemptions++;
            spinlock_release(&cpu_locks[i]);
        }
    }
    spinlock_acquire(&cpu_locks[found]);
    selected_cpu = cpu_id;
    core_table[found].state = CPU_STATE_RUNNING;
    core_table[found].ticks++;
    spinlock_release(&cpu_locks[found]);
    spinlock_release(&smp_lock);
    return 0;
}

uint32_t smp_least_loaded_cpu(void) {
    uint32_t best;
    uint32_t best_queue = ~0U;
    uint64_t best_load = ~0ULL;
    int found = 0;
    uint32_t i;
    spinlock_acquire(&smp_lock);
    best = selected_cpu;
    for (i = 0; i < core_count; i++) {
        if (core_table[i].state == CPU_STATE_OFFLINE || core_table[i].state == CPU_STATE_HALTED) {
            continue;
        }
        if (!found || core_table[i].tasks_dispatched < best_load ||
            (core_table[i].tasks_dispatched == best_load && core_table[i].queue_depth < best_queue)) {
            best = core_table[i].cpu_id;
            best_load = core_table[i].tasks_dispatched;
            best_queue = core_table[i].queue_depth;
            found = 1;
        }
    }
    spinlock_release(&smp_lock);
    return best;
}

uint32_t smp_select_target_cpu(int prefer_ap) {
    uint32_t best = 0;
    uint32_t best_queue = ~0U;
    uint64_t best_load = ~0ULL;
    int found = 0;
    uint32_t i;
    if (prefer_ap) {
        spinlock_acquire(&smp_lock);
        for (i = 0; i < core_count; i++) {
            if (core_table[i].is_bsp) {
                continue;
            }
            if (core_table[i].state == CPU_STATE_OFFLINE || core_table[i].state == CPU_STATE_HALTED) {
                continue;
            }
            if (!found || core_table[i].tasks_dispatched < best_load ||
                (core_table[i].tasks_dispatched == best_load && core_table[i].queue_depth < best_queue)) {
                best = core_table[i].cpu_id;
                best_load = core_table[i].tasks_dispatched;
                best_queue = core_table[i].queue_depth;
                found = 1;
            }
        }
        spinlock_release(&smp_lock);
        if (found) {
            return best;
        }
    }
    return smp_least_loaded_cpu();
}

int smp_dispatch_active(void) {
    return dispatch_active;
}

uint32_t smp_executing_cpu(void) {
    return executing_cpu;
}

int smp_dispatch_task(uint32_t target_cpu, const char *cmd) {
    int idx;
    cpu_core_t *core;
    cpu_state_t prev;
    uint32_t spin;
    uint32_t prev_exec;
    int rc;
    spinlock_acquire(&smp_lock);
    idx = find_core_idx_locked(target_cpu);
    if (idx < 0 || cmd == 0 || cmd[0] == '\0') {
        spinlock_release(&smp_lock);
        return -1;
    }
    core = &core_table[idx];
    if (core->state == CPU_STATE_OFFLINE || core->state == CPU_STATE_HALTED) {
        spinlock_release(&smp_lock);
        return -1;
    }
    if (task_pending[idx] != 0U || task_busy[idx] != 0U) {
        spinlock_release(&smp_lock);
        return -1;
    }
    spinlock_acquire(&cpu_locks[idx]);
    if (queue_push_locked(idx, cmd) != 0) {
        spinlock_release(&cpu_locks[idx]);
        spinlock_release(&smp_lock);
        return -1;
    }
    task_generation[idx]++;
    if (task_generation[idx] == 0U) {
        task_generation[idx] = 1U;
    }
    task_cancel[idx] = 0;
    task_busy[idx] = core->is_bsp ? 0U : 1U;
    prev = core->state;
    prev_exec = executing_cpu;
    if (!core->is_bsp && core->cpu_id != selected_cpu && prev == CPU_STATE_RUNNING) {
        core->preemptions++;
    }
    core->state = CPU_STATE_RUNNING;
    core->exec_status = 1;
    core->tasks_dispatched++;
    core->ticks++;
    text_copy(core->last_cmd, sizeof(core->last_cmd), cmd);
    spinlock_release(&cpu_locks[idx]);
    if (core->is_bsp) {
        executing_cpu = core->cpu_id;
        dispatch_active = 1;
        dispatch_depth++;
        spinlock_release(&smp_lock);
        rc = shell_execute_line(cmd);
        spinlock_acquire(&smp_lock);
        spinlock_acquire(&cpu_locks[idx]);
        if (dispatch_depth > 0) {
            dispatch_depth--;
        }
        dispatch_active = dispatch_depth > 0 ? 1 : 0;
        executing_cpu = dispatch_depth > 0 ? prev_exec : selected_cpu;
        core->last_status = rc;
        core->exec_status = 0;
        core->tasks_completed++;
        core->ticks++;
        core->state = CPU_STATE_RUNNING;
        queue_pop_locked(idx);
        task_cancel[idx] = 0;
        task_busy[idx] = 0;
        spinlock_release(&cpu_locks[idx]);
        spinlock_release(&smp_lock);
        return rc;
    }
    text_copy(task_command[idx], sizeof(task_command[idx]), cmd);
    task_status[idx] = -1;
    spinlock_release(&smp_lock);
    __atomic_store_n(&task_done[idx], 0U, __ATOMIC_RELEASE);
    __atomic_store_n(&task_pending[idx], 1U, __ATOMIC_RELEASE);
    for (spin = 0; spin < SMP_TASK_SPINS; spin++) {
        if (__atomic_load_n(&task_done[idx], __ATOMIC_ACQUIRE) != 0U) {
            rc = task_status[idx];
            spinlock_acquire(&smp_lock);
            spinlock_acquire(&cpu_locks[idx]);
            core->last_status = rc;
            if (core->cpu_id != selected_cpu) {
                core->state = (prev == CPU_STATE_HALTED) ? CPU_STATE_HALTED : CPU_STATE_IDLE;
            }
            core->exec_status = 0;
            if (dispatch_depth == 0) {
                dispatch_active = 0;
                executing_cpu = selected_cpu;
            }
            spinlock_release(&cpu_locks[idx]);
            spinlock_release(&smp_lock);
            return rc;
        }
        __asm__ volatile ("pause");
    }
    spinlock_acquire(&smp_lock);
    spinlock_acquire(&cpu_locks[idx]);
    task_cancel[idx] = 1;
    core->last_status = -1;
    core->exec_status = 0;
    core->preemptions++;
    spinlock_release(&cpu_locks[idx]);
    spinlock_release(&smp_lock);
    for (spin = 0; spin < SMP_TASK_SPINS / 4U; spin++) {
        if (__atomic_load_n(&task_done[idx], __ATOMIC_ACQUIRE) != 0U) {
            break;
        }
        __asm__ volatile ("pause");
    }
    spinlock_acquire(&smp_lock);
    spinlock_acquire(&cpu_locks[idx]);
    if (__atomic_load_n(&task_done[idx], __ATOMIC_ACQUIRE) != 0U) {
        task_pending[idx] = 0;
        task_busy[idx] = 0;
        task_cancel[idx] = 0;
        core->state = CPU_STATE_IDLE;
        if (dispatch_depth > 0 && dispatch_active == 0) {
            dispatch_depth--;
        }
        dispatch_active = dispatch_depth > 0 ? 1 : 0;
        executing_cpu = selected_cpu;
    } else {
        core->state = CPU_STATE_RUNNING;
        core->exec_status = 1;
    }
    spinlock_release(&cpu_locks[idx]);
    spinlock_release(&smp_lock);
    return -1;
}

void smp_record_dispatch(uint32_t cpu_id) {
    int idx;
    spinlock_acquire(&smp_lock);
    idx = find_core_idx_locked(cpu_id);
    if (idx >= 0) {
        spinlock_acquire(&cpu_locks[idx]);
        core_table[idx].tasks_dispatched++;
        core_table[idx].ticks++;
        spinlock_release(&cpu_locks[idx]);
    }
    spinlock_release(&smp_lock);
}

void smp_note_command(uint32_t cpu_id, const char *cmd) {
    int idx;
    if (cmd == 0 || cmd[0] == '\0') {
        return;
    }
    spinlock_acquire(&smp_lock);
    idx = find_core_idx_locked(cpu_id);
    if (idx >= 0) {
        spinlock_acquire(&cpu_locks[idx]);
        text_copy(core_table[idx].last_cmd, sizeof(core_table[idx].last_cmd), cmd);
        if (dispatch_active) {
            core_table[idx].exec_status = 1;
        }
        spinlock_release(&cpu_locks[idx]);
    }
    spinlock_release(&smp_lock);
}

const cpu_core_t *smp_get_core(uint32_t idx) {
    const cpu_core_t *core;
    spinlock_acquire(&smp_lock);
    core = (idx < core_count) ? &core_table[idx] : 0;
    spinlock_release(&smp_lock);
    return core;
}

static void print_cpu_list(void) {
    uint32_t i;
    uint32_t count;
    uint32_t selected;
    spinlock_acquire(&smp_lock);
    count = core_count;
    selected = selected_cpu;
    spinlock_release(&smp_lock);
    for (i = 0; i < count; i++) {
        cpu_core_t core;
        spinlock_acquire(&smp_lock);
        spinlock_acquire(&cpu_locks[i]);
        core = core_table[i];
        spinlock_release(&cpu_locks[i]);
        spinlock_release(&smp_lock);
        emit_amber("cpu ");
        emit_green_u64(core.cpu_id);
        emit_amber(" lapic ");
        emit_green_u64(core.lapic_id);
        emit_amber(" role ");
        emit_green(core.is_bsp ? "bsp" : "ap");
        emit_amber(" state ");
        emit_green(state_name(core.state));
        emit_amber(" tasks ");
        emit_green_u64(core.tasks_dispatched);
        emit_amber(" done ");
        emit_green_u64(core.tasks_completed);
        emit_amber(" ticks ");
        emit_green_u64(core.ticks);
        emit_amber(" preempt ");
        emit_green_u64(core.preemptions);
        emit_amber(" status ");
        emit_green_u64((uint64_t)(core.last_status < 0 ? 0 : core.last_status));
        emit_amber(" queue ");
        emit_green_u64(core.queue_depth);
        emit_amber(" exec ");
        emit_green_u64((uint64_t)(core.exec_status < 0 ? 0 : core.exec_status));
        emit_amber(" cmd ");
        emit_green(core.last_cmd[0] != '\0' ? core.last_cmd : "none");
        if (core.cpu_id == selected) {
            emit_amber(" selected ");
            emit_green("yes");
        }
        emit_newline();
    }
}

static void print_cpu_info(void) {
    cpu_core_t core;
    int have_core = 0;
    uint32_t i;
    uint32_t online = 0;
    uint32_t count;
    uint32_t selected;
    uint32_t queued = 0;
    spinlock_acquire(&smp_lock);
    count = core_count;
    selected = selected_cpu;
    for (i = 0; i < core_count; i++) {
        if (core_table[i].state != CPU_STATE_OFFLINE) {
            online++;
        }
        queued += core_table[i].queue_depth;
        if (core_table[i].cpu_id == selected_cpu) {
            core = core_table[i];
            have_core = 1;
        }
    }
    spinlock_release(&smp_lock);
    emit_amber("cores ");
    emit_green_u64(count);
    emit_amber(" online ");
    emit_green_u64(online);
    emit_amber(" active ");
    emit_green_u64(selected);
    emit_amber(" least-loaded ");
    emit_green_u64(smp_least_loaded_cpu());
    emit_amber(" target ");
    emit_green_u64(smp_select_target_cpu(1));
    emit_amber(" queued ");
    emit_green_u64(queued);
    if (have_core) {
        emit_amber(" state ");
        emit_green(state_name(core.state));
        emit_amber(" lapic ");
        emit_green_u64(core.lapic_id);
        emit_amber(" ticks ");
        emit_green_u64(core.ticks);
        emit_amber(" preempt ");
        emit_green_u64(core.preemptions);
        emit_amber(" status ");
        emit_green_u64((uint64_t)(core.last_status < 0 ? 0 : core.last_status));
    }
    emit_newline();
}

int smp_execute_command(const char *line) {
    if (line == 0) {
        return -1;
    }
    while (*line == ' ') {
        line++;
    }
    if (text_equal(line, "cpu") || text_equal(line, "cpu list") || text_equal(line, "smp stats")) {
        print_cpu_list();
        return 0;
    }
    if (text_equal(line, "cpu info")) {
        print_cpu_info();
        return 0;
    }
    if (text_starts(line, "cpu select ")) {
        uint32_t id = parse_u32(line + 11);
        if (smp_select_cpu(id) != 0) {
            emit_amber("error ");
            emit_green("invalid cpu id");
            emit_newline();
            return -1;
        }
        emit_amber("cpu ");
        emit_green_u64(smp_current_cpu());
        emit_amber(" state ");
        emit_green("running");
        emit_newline();
        return 0;
    }
    if (text_starts(line, "cpu dispatch ")) {
        const char *rest = line + 13;
        char tok[16];
        size_t i = 0;
        const char *cmd;
        uint32_t target;
        int rc;
        while (*rest == ' ') {
            rest++;
        }
        while (rest[i] && rest[i] != ' ' && i + 1 < sizeof(tok)) {
            tok[i] = rest[i];
            i++;
        }
        tok[i] = '\0';
        cmd = rest + i;
        while (*cmd == ' ') {
            cmd++;
        }
        if (tok[0] == '\0' || cmd[0] == '\0') {
            emit_amber("error ");
            emit_green("dispatch requires target and command");
            emit_newline();
            return -1;
        }
        target = text_equal(tok, "auto") ? smp_select_target_cpu(1) : parse_u32(tok);
        if (find_core_idx(target) < 0) {
            emit_amber("error ");
            emit_green("invalid cpu id");
            emit_newline();
            return -1;
        }
        emit_amber("dispatch cpu ");
        emit_green_u64(target);
        emit_amber(" cmd ");
        emit_green(cmd);
        emit_newline();
        rc = smp_dispatch_task(target, cmd);
        emit_amber("completed cpu ");
        emit_green_u64(target);
        emit_amber(" status ");
        emit_green(rc == 0 ? "ok" : "error");
        emit_newline();
        return rc;
    }
    return -1;
}
