#include "dispatch.h"
#include "lock.h"
#include "../shell.h"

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

static void print_cpu_list(void) {
    uint32_t i;
    uint32_t count;
    uint32_t selected;
    spinlock_acquire(&smp_table_lock);
    count = smp_core_count;
    selected = smp_selected_cpu;
    spinlock_release(&smp_table_lock);
    for (i = 0; i < count; i++) {
        cpu_core_t core;
        spinlock_acquire(&smp_table_lock);
        spinlock_acquire(&smp_cpu_locks[i]);
        core = smp_core_table[i];
        spinlock_release(&smp_cpu_locks[i]);
        spinlock_release(&smp_table_lock);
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
    spinlock_acquire(&smp_table_lock);
    count = smp_core_count;
    selected = smp_selected_cpu;
    for (i = 0; i < smp_core_count; i++) {
        if (smp_core_table[i].state != CPU_STATE_OFFLINE) {
            online++;
        }
        queued += smp_core_table[i].queue_depth;
        if (smp_core_table[i].cpu_id == smp_selected_cpu) {
            core = smp_core_table[i];
            have_core = 1;
        }
    }
    spinlock_release(&smp_table_lock);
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
        if (smp_find_core_index(target) < 0) {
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
