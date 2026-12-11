#include "smp.h"
#include "shell.h"
#include "../boot/requests.h"
#include "../mm/pmm.h"
#include "../mm/vmm.h"

#define SMP_STACK_PAGES 16U
#define SMP_START_SPINS 2000000U
#define SMP_TASK_SPINS 400000000U

static cpu_core_t core_table[SMP_MAX_CPUS];
static uint32_t core_count = 0;
static uint32_t selected_cpu = 0;
static volatile uint32_t started_flags[SMP_MAX_CPUS];
static volatile uint32_t task_pending[SMP_MAX_CPUS];
static volatile uint32_t task_done[SMP_MAX_CPUS];
static volatile int task_status[SMP_MAX_CPUS];
static char task_command[SMP_MAX_CPUS][SMP_TASK_CMD_CAP];
static volatile uint32_t executing_cpu = 0;
static volatile int dispatch_active = 0;
static int smp_ready = 0;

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
    uint32_t i;
    for (i = 0; i < core_count; i++) {
        if (core_table[i].cpu_id == cpu_id) {
            return (int)i;
        }
    }
    return -1;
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
        core_table[idx].state = CPU_STATE_IDLE;
        started_flags[idx] = 1;
    }
    for (;;) {
        if (idx >= 0 && task_pending[idx] != 0U) {
            core_table[idx].state = CPU_STATE_RUNNING;
            executing_cpu = core_table[idx].cpu_id;
            dispatch_active = 1;
            task_status[idx] = shell_execute_line(task_command[idx]);
            core_table[idx].last_status = task_status[idx];
            core_table[idx].tasks_completed++;
            core_table[idx].ticks++;
            dispatch_active = 0;
            if (!core_table[idx].is_bsp && core_table[idx].cpu_id != selected_cpu) {
                core_table[idx].state = CPU_STATE_IDLE;
            }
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
    core->tasks_dispatched = 0;
    core->tasks_completed = 0;
    core->last_status = 0;
    core->last_cmd[0] = '\0';
    started_flags[core_count] = is_bsp ? 1U : 0U;
    task_pending[core_count] = 0;
    task_done[core_count] = 0;
    task_status[core_count] = 0;
    task_command[core_count][0] = '\0';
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
    core_count = 0;
    selected_cpu = 0;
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
    return core_count;
}

uint32_t smp_current_cpu(void) {
    return selected_cpu;
}

int smp_select_cpu(uint32_t cpu_id) {
    uint32_t i;
    int found = -1;
    for (i = 0; i < core_count; i++) {
        if (core_table[i].cpu_id == cpu_id) {
            found = (int)i;
            break;
        }
    }
    if (found < 0) {
        return -1;
    }
    if (core_table[found].state == CPU_STATE_OFFLINE || core_table[found].state == CPU_STATE_HALTED) {
        return -1;
    }
    for (i = 0; i < core_count; i++) {
        if (core_table[i].cpu_id == selected_cpu && !core_table[i].is_bsp &&
            core_table[i].state == CPU_STATE_RUNNING) {
            core_table[i].state = CPU_STATE_IDLE;
        }
    }
    selected_cpu = cpu_id;
    core_table[found].state = CPU_STATE_RUNNING;
    return 0;
}

uint32_t smp_least_loaded_cpu(void) {
    uint32_t best = selected_cpu;
    uint64_t best_load = ~0ULL;
    int found = 0;
    uint32_t i;
    for (i = 0; i < core_count; i++) {
        if (core_table[i].state == CPU_STATE_OFFLINE || core_table[i].state == CPU_STATE_HALTED) {
            continue;
        }
        if (!found || core_table[i].tasks_dispatched < best_load) {
            best = core_table[i].cpu_id;
            best_load = core_table[i].tasks_dispatched;
            found = 1;
        }
    }
    return best;
}

uint32_t smp_select_target_cpu(int prefer_ap) {
    uint32_t best = 0;
    uint64_t best_load = ~0ULL;
    int found = 0;
    uint32_t i;
    if (prefer_ap) {
        for (i = 0; i < core_count; i++) {
            if (core_table[i].is_bsp) {
                continue;
            }
            if (core_table[i].state == CPU_STATE_OFFLINE || core_table[i].state == CPU_STATE_HALTED) {
                continue;
            }
            if (!found || core_table[i].tasks_dispatched < best_load) {
                best = core_table[i].cpu_id;
                best_load = core_table[i].tasks_dispatched;
                found = 1;
            }
        }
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
    int idx = find_core_idx(target_cpu);
    cpu_core_t *core;
    cpu_state_t prev;
    uint32_t spin;
    int rc;
    if (idx < 0 || cmd == 0 || cmd[0] == '\0') {
        return -1;
    }
    core = &core_table[idx];
    if (core->state == CPU_STATE_OFFLINE || core->state == CPU_STATE_HALTED) {
        return -1;
    }
    if (task_pending[idx] != 0U) {
        return -1;
    }
    prev = core->state;
    core->state = CPU_STATE_RUNNING;
    core->tasks_dispatched++;
    core->ticks++;
    text_copy(core->last_cmd, sizeof(core->last_cmd), cmd);
    if (core->is_bsp) {
        executing_cpu = core->cpu_id;
        dispatch_active = 1;
        rc = shell_execute_line(cmd);
        dispatch_active = 0;
        executing_cpu = selected_cpu;
        core->last_status = rc;
        core->tasks_completed++;
        core->ticks++;
        core->state = CPU_STATE_RUNNING;
        return rc;
    }
    text_copy(task_command[idx], sizeof(task_command[idx]), cmd);
    task_status[idx] = -1;
    __atomic_store_n(&task_done[idx], 0U, __ATOMIC_RELEASE);
    __atomic_store_n(&task_pending[idx], 1U, __ATOMIC_RELEASE);
    for (spin = 0; spin < SMP_TASK_SPINS; spin++) {
        if (__atomic_load_n(&task_done[idx], __ATOMIC_ACQUIRE) != 0U) {
            rc = task_status[idx];
            core->last_status = rc;
            if (core->cpu_id != selected_cpu) {
                core->state = (prev == CPU_STATE_HALTED) ? CPU_STATE_HALTED : CPU_STATE_IDLE;
            }
            return rc;
        }
        __asm__ volatile ("pause");
    }
    task_pending[idx] = 0;
    core->last_status = -1;
    core->state = CPU_STATE_IDLE;
    return -1;
}

void smp_record_dispatch(uint32_t cpu_id) {
    uint32_t i;
    for (i = 0; i < core_count; i++) {
        if (core_table[i].cpu_id == cpu_id) {
            core_table[i].tasks_dispatched++;
            core_table[i].ticks++;
            return;
        }
    }
}

const cpu_core_t *smp_get_core(uint32_t idx) {
    if (idx >= core_count) {
        return 0;
    }
    return &core_table[idx];
}

static void print_cpu_list(void) {
    uint32_t i;
    for (i = 0; i < core_count; i++) {
        const cpu_core_t *core = &core_table[i];
        emit_amber("cpu ");
        emit_green_u64(core->cpu_id);
        emit_amber(" lapic ");
        emit_green_u64(core->lapic_id);
        emit_amber(" role ");
        emit_green(core->is_bsp ? "bsp" : "ap");
        emit_amber(" state ");
        emit_green(state_name(core->state));
        emit_amber(" tasks ");
        emit_green_u64(core->tasks_dispatched);
        emit_amber(" done ");
        emit_green_u64(core->tasks_completed);
        emit_amber(" ticks ");
        emit_green_u64(core->ticks);
        emit_amber(" status ");
        emit_green_u64((uint64_t)(core->last_status < 0 ? 0 : core->last_status));
        if (core->last_cmd[0] != '\0') {
            emit_amber(" cmd ");
            emit_green(core->last_cmd);
        }
        if (core->cpu_id == selected_cpu) {
            emit_amber(" selected ");
            emit_green("yes");
        }
        emit_newline();
    }
}

static void print_cpu_info(void) {
    const cpu_core_t *core = 0;
    uint32_t i;
    uint32_t online = 0;
    for (i = 0; i < core_count; i++) {
        if (core_table[i].state != CPU_STATE_OFFLINE) {
            online++;
        }
        if (core_table[i].cpu_id == selected_cpu) {
            core = &core_table[i];
        }
    }
    emit_amber("cores ");
    emit_green_u64(core_count);
    emit_amber(" online ");
    emit_green_u64(online);
    emit_amber(" active ");
    emit_green_u64(selected_cpu);
    emit_amber(" least-loaded ");
    emit_green_u64(smp_least_loaded_cpu());
    emit_amber(" target ");
    emit_green_u64(smp_select_target_cpu(1));
    if (core != 0) {
        emit_amber(" state ");
        emit_green(state_name(core->state));
        emit_amber(" lapic ");
        emit_green_u64(core->lapic_id);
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
        emit_green_u64(selected_cpu);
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
