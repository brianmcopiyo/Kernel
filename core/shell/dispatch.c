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

    if (str_equals(cmd, "gui")) {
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
    if (str_equals(cmd, "top")) {
        const struct termdiag_snapshot *st = termdiag_get();
        shell_emit_raw_puts("top tasks=");
        bound64_put_dec((uint64_t)(st ? st->tasks : 0U));
        shell_emit_raw_puts(" cpus=");
        bound64_put_dec((uint64_t)(st ? st->cpus : 0U));
        shell_emit_raw_puts(" ticks=");
        bound64_put_dec(st ? st->ticks : 0ULL);
        shell_emit_raw_putc('\n');
        return 0;
    }
    if (str_equals(cmd, "cpuinfo")) {
        const struct termdiag_snapshot *st = termdiag_get();
        shell_emit_raw_puts("cpuinfo cpus=");
        bound64_put_dec((uint64_t)(st ? st->cpus : 1U));
        shell_emit_raw_puts(" ticks=");
        bound64_put_dec(st ? st->ticks : 0ULL);
        shell_emit_raw_putc('\n');
        return 0;
    }
    if (str_equals(cmd, "memview") || str_equals(cmd, "memory") || str_equals(cmd, "memtest")) {
        const struct termdiag_snapshot *st = termdiag_get();
        shell_emit_raw_puts("memview used=");
        bound64_put_dec(st ? st->mem_used : 0ULL);
        shell_emit_raw_puts(" free=");
        bound64_put_dec(st ? st->mem_free : 0ULL);
        shell_emit_raw_putc('\n');
        return 0;
    }
    if (str_equals(cmd, "fsview")) {
        const struct termdiag_snapshot *st = termdiag_get();
        shell_emit_raw_puts("fsview files=");
        bound64_put_dec((uint64_t)(st ? st->files : 0U));
        shell_emit_raw_putc('\n');
        return 0;
    }
    if (str_equals(cmd, "netstat")) {
        const struct termdiag_snapshot *st = termdiag_get();
        shell_emit_raw_puts("netstat ready=");
        bound64_put_dec((uint64_t)(st ? st->net_ready : 0U));
        shell_emit_raw_putc('\n');
        return 0;
    }
    if (str_equals(cmd, "dmesg")) {
        uint32_t hits = 0;
        (void)termlog_search("boot", &hits);
        shell_emit_raw_puts("dmesg count=");
        bound64_put_dec((uint64_t)termlog_count());
        shell_emit_raw_puts(" hits=");
        bound64_put_dec((uint64_t)hits);
        shell_emit_raw_puts(" level=");
        bound64_put_dec((uint64_t)termlog_last_level());
        shell_emit_raw_putc('\n');
        return 0;
    }
    if (str_equals(cmd, "perf")) {
        const struct termdiag_snapshot *st = termdiag_get();
        shell_emit_raw_puts("perf ticks=");
        bound64_put_dec(st ? st->ticks : 0ULL);
        shell_emit_raw_puts(" tasks=");
        bound64_put_dec((uint64_t)(st ? st->tasks : 0U));
        shell_emit_raw_puts(" logs=");
        bound64_put_dec((uint64_t)(st ? st->log_count : 0U));
        shell_emit_raw_putc('\n');
        return 0;
    }

    if (store_is_session_active()) {
        char word[24];
        size_t n = 0;
        while (cmd[n] != '\0' && cmd[n] != ' ' && n + 1U < sizeof(word)) {
            word[n] = cmd[n];
            n++;
        }
        word[n] = '\0';
        if (str_equals(word, "exit") || str_equals(word, "quit")) {
            store_set_session_active(0);
            return 0;
        }
        if (str_equals(cmd, "store")) {
            return store_execute_command("");
        }
        if (str_starts_with(cmd, "store ")) {
            return store_execute_command(cmd + 6);
        }
        return store_execute_command(cmd);
    }

    size_t clen = str_len(cmd);
    if (!(str_equals(cmd, "source") || str_starts_with(cmd, "source ")) &&
        clen > 3U && cmd[clen - 3U] == '.' && cmd[clen - 2U] == 's' && cmd[clen - 1U] == 'h') {
        return shell_source_script(cmd);
    }

    if (str_equals(cmd, "help")) {
        shell_emit_flag_puts("Commands: ");
        shell_set_color_role(COLOR_COMMAND);
        shell_emit_puts("help, man, uptime, ticks, meminfo, memory, memtest, memview, pci, disks, readtest, ls, find, repeat, history, hsearch, set, env, alias, unalias, source, stat, cat, write, append, truncate, rm, cp, mv, compress, decompress, mkdir, rmdir, cd, pwd, df, grep, head, tail, wc, sort, uniq, net, bus, time, status, dma, audit, ipc, sync, drv, coreinv, inv, con, type, term, klog, dmesg, theme, tty, split, top, cpuinfo, fsview, netstat, perf, store, app, clear, whoami, id, user, su, chmod, chown, cpu, smp, mem, gpu, gui, arch, width, bound64, exc, pf, sched, tasks, sleep, ring, usermode, syscall, blk, rfs");
        shell_set_color_role(COLOR_DATA);
        shell_emit_puts("\n");
        return 0;
    }
    if (str_equals(cmd, "uptime")) {
        uint64_t ticks = pit_get_ticks();
        uint32_t freq = pit_get_frequency();
        uint64_t seconds = (freq > 0U) ? (ticks / freq) : 0U;
        shell_emit_put_dec(seconds);
        shell_emit_flag_puts("s\n");
        return 0;
    }
    if (str_equals(cmd, "ticks")) {
        shell_emit_put_dec(pit_get_ticks());
        shell_emit_puts("\n");
        return 0;
    }
    if (str_equals(cmd, "meminfo")) {
        struct pmm_stats stats = pmm_get_stats();
        shell_emit_flag_puts("Total pages: ");
        shell_emit_put_dec(stats.total_pages);
        shell_emit_flag_puts(" Free pages: ");
        shell_emit_put_dec(stats.free_pages);
        shell_emit_puts("\n");
        return 0;
    }
    if (str_equals(cmd, "pci")) {
        return print_pci_devices();
    }
    if (str_equals(cmd, "disks")) {
        return print_disks();
    }
    if (str_equals(cmd, "readtest")) {
        return run_readtest();
    }
    if (str_equals(cmd, "ls") || str_starts_with(cmd, "ls ")) {
        return run_ls(cmd + 2);
    }
    if (str_equals(cmd, "find") || str_starts_with(cmd, "find ")) {
        return run_find(cmd + 4);
    }
    if (str_starts_with(cmd, "repeat ")) {
        return run_repeat(cmd + 7);
    }
    if (str_equals(cmd, "history") || str_starts_with(cmd, "history ")) {
        return run_history(cmd + 7);
    }
    if (str_starts_with(cmd, "set ")) {
        return run_set(cmd + 4);
    }
    if (str_equals(cmd, "env")) {
        return run_env();
    }
    if (str_equals(cmd, "alias") || str_starts_with(cmd, "alias ")) {
        return run_alias(cmd + 5);
    }
    if (str_starts_with(cmd, "unalias ")) {
        return run_unalias(cmd + 8);
    }
    if (str_starts_with(cmd, "source ")) {
        return run_source(cmd + 7);
    }
    if (str_starts_with(cmd, "stat ")) {
        return run_stat(cmd + 5);
    }
    if (str_equals(cmd, "cat") || str_starts_with(cmd, "cat ")) {
        return run_cat((str_equals(cmd, "cat")) ? "" : (cmd + 4));
    }
    if (str_starts_with(cmd, "write ")) {
        return run_write(cmd + 6);
    }
    if (str_starts_with(cmd, "append ")) {
        return run_append(cmd + 7);
    }
    if (str_starts_with(cmd, "truncate ")) {
        return run_truncate(cmd + 9);
    }
    if (str_starts_with(cmd, "rm ")) {
        return run_rm(cmd + 3);
    }
    if (str_starts_with(cmd, "cp ")) {
        return run_cp(cmd + 3);
    }
    if (str_starts_with(cmd, "mv ")) {
        return run_mv(cmd + 3);
    }
    if (str_starts_with(cmd, "compress ")) {
        return run_compress(cmd + 9);
    }
    if (str_starts_with(cmd, "decompress ")) {
        return run_decompress(cmd + 11);
    }
    if (str_starts_with(cmd, "mkdir ")) {
        return run_mkdir(cmd + 6);
    }
    if (str_starts_with(cmd, "rmdir ")) {
        return run_rmdir(cmd + 6);
    }
    if (str_equals(cmd, "cd") || str_starts_with(cmd, "cd ")) {
        return run_cd(cmd + 2);
    }
    if (str_equals(cmd, "pwd")) {
        return run_pwd();
    }
    if (str_equals(cmd, "df")) {
        return run_df();
    }
    if (str_equals(cmd, "grep") || str_starts_with(cmd, "grep ")) {
        return run_grep(cmd + 4);
    }
    if (str_equals(cmd, "head") || str_starts_with(cmd, "head ")) {
        return run_head(str_equals(cmd, "head") ? "" : (cmd + 4));
    }
    if (str_equals(cmd, "tail") || str_starts_with(cmd, "tail ")) {
        return run_tail(str_equals(cmd, "tail") ? "" : (cmd + 4));
    }
    if (str_equals(cmd, "wc") || str_starts_with(cmd, "wc ")) {
        return run_wc(str_equals(cmd, "wc") ? "" : (cmd + 2));
    }
    if (str_equals(cmd, "sort") || str_starts_with(cmd, "sort ")) {
        return run_sort(str_equals(cmd, "sort") ? "" : (cmd + 4));
    }
    if (str_equals(cmd, "uniq") || str_starts_with(cmd, "uniq ")) {
        return run_uniq(str_equals(cmd, "uniq") ? "" : (cmd + 4));
    }
    if (str_equals(cmd, "net")) {
        return run_net();
    }
    if (str_equals(cmd, "store") || str_starts_with(cmd, "store ")) {
        return run_store(str_equals(cmd, "store") ? "" : (cmd + 5));
    }
    if (str_equals(cmd, "app") || str_starts_with(cmd, "app ")) {
        return run_app(str_equals(cmd, "app") ? "" : (cmd + 3));
    }
    if (str_equals(cmd, "clear")) {
        console_init(0xE6EDF3U, 0x141820U);
        return 0;
    }

    char app_name[32];
    const char *app_args = next_token(cmd, app_name, sizeof(app_name));
    if (app_name[0] != '\0' && store_launch_registered_app(app_name, app_args) == 0) {
        return 0;
    }

    shell_set_color_role(COLOR_ERROR);
    shell_emit_puts("Unknown command: ");
    shell_emit_puts(cmd);
    shell_emit_puts("\n");
    shell_reset_color_role();
    shell_suggest_commands(cmd);
    return -1;
}
