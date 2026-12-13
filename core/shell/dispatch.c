#include "internal.h"

int execute_single_command(const char *cmd) {
    if (!smp_dispatch_active()) {
        smp_record_dispatch(smp_current_cpu());
        smp_note_command(smp_current_cpu(), cmd);
    } else {
        smp_record_dispatch(smp_executing_cpu());
        smp_note_command(smp_executing_cpu(), cmd);
    }
    shell_set_color_role(COLOR_DATA);
    int status = dispatch_single_command(cmd);
    shell_reset_color_role();
    return status;
}

int dispatch_single_command(const char *cmd) {
    char resolved[SHELL_STAGE_MAX];
    resolve_alias_stage(cmd, resolved, sizeof(resolved));
    cmd = resolved;

    while (*cmd == ' ') {
        cmd++;
    }
    if (*cmd == '\0') {
        return 0;
    }

    if (str_equals(cmd, "whoami") || str_equals(cmd, "id") ||
        str_equals(cmd, "user") || str_starts_with(cmd, "user ") ||
        str_equals(cmd, "su") || str_starts_with(cmd, "su ") ||
        str_starts_with(cmd, "chmod ") || str_starts_with(cmd, "chown ")) {
        return auth_execute_command(cmd);
    }

    if (str_equals(cmd, "cpu") || str_starts_with(cmd, "cpu ") ||
        str_equals(cmd, "smp stats") || str_starts_with(cmd, "smp ")) {
        if (str_starts_with(cmd, "cpu dispatch ")) {
            int released = 0;
            int rc;
            if (!smp_dispatch_active()) {
                spinlock_release(&shell_lock);
                released = 1;
            }
            rc = smp_execute_command(cmd);
            if (released) {
                spinlock_acquire(&shell_lock);
            }
            return rc;
        }
        return smp_execute_command(cmd);
    }

    if (str_equals(cmd, "mem") || str_starts_with(cmd, "mem ")) {
        return mem_execute_command(cmd);
    }

    if (str_equals(cmd, "gpu") || str_starts_with(cmd, "gpu ")) {
        return gpu_execute_command(cmd);
    }

    if (str_equals(cmd, "gui") || str_starts_with(cmd, "gui ")) {
        return gui_execute_command(cmd);
    }

    if (str_equals(cmd, "arch")) {
        return run_arch_command();
    }

    if (str_equals(cmd, "width")) {
        return run_width_command();
    }

    if (str_equals(cmd, "bound64")) {
        return run_bound64_command();
    }

    if (str_equals(cmd, "exc")) {
        return run_exc_command();
    }

    if (str_equals(cmd, "pf")) {
        return run_pf_command();
    }

    if (str_equals(cmd, "sched")) {
        return run_sched_command();
    }

    if (str_equals(cmd, "tasks")) {
        return run_tasks_command();
    }

    if (str_equals(cmd, "sleep")) {
        return run_sleep_command("");
    }

    if (str_starts_with(cmd, "sleep ")) {
        return run_sleep_command(cmd + 6);
    }

    if (str_equals(cmd, "jobs")) {
        return run_jobs_command();
    }

    if (str_equals(cmd, "fg")) {
        return run_fg_command("");
    }

    if (str_starts_with(cmd, "fg ")) {
        return run_fg_command(cmd + 3);
    }

    if (str_equals(cmd, "bg")) {
        return run_bg_command("");
    }

    if (str_starts_with(cmd, "bg ")) {
        return run_bg_command(cmd + 3);
    }

    if (str_equals(cmd, "ring")) {
        return run_ring_command();
    }

    if (str_equals(cmd, "usermode") || str_equals(cmd, "userabi")) {
        return run_usermode_command();
    }

    if (str_equals(cmd, "syscall")) {
        return run_syscall_command("");
    }

    if (str_starts_with(cmd, "syscall ")) {
        return run_syscall_command(cmd + 8);
    }

    if (str_equals(cmd, "blk")) {
        return run_blk_command();
    }

    if (str_equals(cmd, "rfs")) {
        return run_rfs_command();
    }

    if (str_equals(cmd, "bus")) {
        return run_bus_command();
    }

    if (str_equals(cmd, "time")) {
        return run_time_command();
    }

    if (str_equals(cmd, "status")) {
        return run_status_command();
    }

    if (str_equals(cmd, "dma")) {
        return run_dma_command();
    }

    if (str_equals(cmd, "audit")) {
        return run_audit_command();
    }

    if (str_equals(cmd, "ipc")) {
        return run_ipc_command();
    }

    if (str_equals(cmd, "sync")) {
        return run_sync_command();
    }

    if (str_equals(cmd, "drv")) {
        return run_drv_command();
    }
    if (str_equals(cmd, "coreinv")) {
        return run_coreinv_command();
    }
    if (str_equals(cmd, "inv")) {
        return run_inv_command();
    }
    if (str_equals(cmd, "con")) {
        return run_con_command();
    }
    if (str_equals(cmd, "type")) {
        return run_type_command();
    }
    if (str_equals(cmd, "term")) {
        return run_term_command();
    }
    if (str_equals(cmd, "klog")) {
        return run_klog_command();
    }
    if (str_equals(cmd, "man") || str_starts_with(cmd, "man ")) {
        const char *topic = str_equals(cmd, "man") ? "help" : (cmd + 4);
        while (*topic == ' ') {
            topic++;
        }
        shell_emit_raw_puts("man topic=");
        shell_emit_raw_puts(topic[0] != '\0' ? topic : "help");
        shell_emit_raw_puts(" text=");
        shell_emit_raw_puts(termhelp_lookup(topic[0] != '\0' ? topic : "help"));
        shell_emit_raw_putc('\n');
        return 0;
    }
    if (str_equals(cmd, "theme")) {
        shell_emit_raw_puts("theme id=0 name=default status=0\n");
        return 0;
    }
    if (str_equals(cmd, "hsearch") || str_starts_with(cmd, "hsearch ")) {
        const char *needle = str_equals(cmd, "hsearch") ? "" : (cmd + 8);
        size_t hits = 0;
        size_t i;
        while (*needle == ' ') {
            needle++;
        }
        for (i = 0; i < history_count; i++) {
            if (needle[0] == '\0' || str_starts_with(history_entries[i], needle)) {
                hits++;
            }
        }
        shell_emit_raw_puts("hsearch hits=");
        bound64_put_dec((uint64_t)hits);
        shell_emit_raw_puts(" hist=");
        bound64_put_dec((uint64_t)history_count);
        shell_emit_raw_putc('\n');
        return 0;
    }
    if (str_equals(cmd, "tty") || str_starts_with(cmd, "tty ")) {
        uint32_t id = termsess_current();
        if (str_starts_with(cmd, "tty ") && cmd[4] >= '0' && cmd[4] <= '3') {
            id = (uint32_t)(cmd[4] - '0');
            (void)termsess_select(id);
        }
        shell_emit_raw_puts("tty id=");
        bound64_put_dec((uint64_t)termsess_current());
        shell_emit_raw_puts(" panes=");
        bound64_put_dec((uint64_t)termsess_panes());
        shell_emit_raw_puts(" split=");
        bound64_put_dec((uint64_t)termsess_split());
        shell_emit_raw_putc('\n');
        return 0;
    }
    if (str_equals(cmd, "split")) {
        uint32_t next = (termsess_split() == TERMSESS_SPLIT_NONE) ? TERMSESS_SPLIT_HORIZ : TERMSESS_SPLIT_NONE;
        (void)termsess_set_split(next);
        shell_emit_raw_puts("split mode=");
        bound64_put_dec((uint64_t)termsess_split());
        shell_emit_raw_puts(" panes=");
        bound64_put_dec((uint64_t)termsess_panes());
        shell_emit_raw_putc('\n');
        return 0;
    }
    return dispatch_more_commands(cmd);
}
