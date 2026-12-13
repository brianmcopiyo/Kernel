#include "internal.h"


int dispatch_more_commands(const char *cmd) {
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
