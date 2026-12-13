#include "internal.h"

int run_arch_command(void) {
    shell_emit_variant_identity();
    return 0;
}

int run_width_command(void) {
    shell_emit_flag_puts("width: ");
    shell_set_color_role(COLOR_DATA);
    shell_emit_put_dec((uint64_t)variant_width_bits());
    shell_emit_putc('\n');
    shell_emit_flag_puts("word: ");
    shell_emit_put_dec((uint64_t)variant_word_bits());
    shell_emit_putc('\n');
    shell_emit_flag_puts("address: ");
    shell_emit_put_dec((uint64_t)variant_addr_bits());
    shell_emit_putc('\n');
    return 0;
}

void bound64_put_dec(uint64_t value) {
    char digits[24];
    int n = 0;
    if (value == 0ULL) {
        shell_emit_raw_putc('0');
        return;
    }
    while (value > 0ULL && n < 23) {
        digits[n++] = (char)('0' + (value % 10ULL));
        value /= 10ULL;
    }
    while (n > 0) {
        shell_emit_raw_putc(digits[--n]);
    }
}

void bound64_put_hex64(uint64_t value) {
    static const char hex_digits[] = "0123456789abcdef";
    unsigned int shift = 60U;
    for (;;) {
        shell_emit_raw_putc(hex_digits[(value >> shift) & 0xFULL]);
        if (shift == 0U) {
            break;
        }
        shift -= 4U;
    }
}

int run_bound64_command(void) {
    const uint64_t kernel_base = 0xffffffff80000000ULL;
    const uint64_t hhdm_base = 0xffff800000000000ULL;
    const uint64_t page_size = 4096ULL;
    shell_emit_raw_puts("canon-ok=");
    bound64_put_dec((uint64_t)variant_canonical_addr_ok(kernel_base));
    shell_emit_raw_puts(" canon-bad=");
    bound64_put_dec((uint64_t)variant_canonical_addr_ok(0x0000800000000000ULL));
    shell_emit_raw_puts(" hh-ok=");
    bound64_put_dec((uint64_t)variant_higher_half_ok(kernel_base));
    shell_emit_raw_puts(" base-ok=");
    bound64_put_dec((uint64_t)variant_kernel_base_ok(kernel_base));
    shell_emit_raw_puts(" hhdm-ok=");
    bound64_put_dec((uint64_t)variant_hhdm_bound_ok(hhdm_base));
    shell_emit_raw_puts(" hhdm-bad=");
    bound64_put_dec((uint64_t)variant_hhdm_bound_ok(0x0000000000100000ULL));
    shell_emit_raw_puts(" dma-ok=");
    bound64_put_dec((uint64_t)variant_dma_bound_ok(0x1000ULL, page_size));
    shell_emit_raw_puts(" dma-bad=");
    bound64_put_dec((uint64_t)variant_dma_bound_ok(0xFF0000ULL, 0x20000ULL));
    shell_emit_raw_puts(" page-ok=");
    bound64_put_dec((uint64_t)variant_page_bound_ok(kernel_base, page_size));
    shell_emit_raw_puts(" align=");
    bound64_put_hex64(variant_page_align64(kernel_base | 0x80ULL));
    shell_emit_raw_puts(" ext-ok=");
    bound64_put_dec((uint64_t)variant_extent_ok(kernel_base, page_size));
    shell_emit_raw_puts(" ext-bad=");
    bound64_put_dec((uint64_t)variant_extent_ok(0x0000800000000000ULL, page_size));
    shell_emit_raw_putc('\n');
    return 0;
}

int run_exc_command(void) {
    const struct exception_record *rec = exception_last();
    shell_emit_raw_puts("exc name=");
    shell_emit_raw_puts(exception_vector_name(rec->vector));
    shell_emit_raw_puts(" vector=");
    bound64_put_dec((uint64_t)rec->vector);
    shell_emit_raw_puts(" count=");
    bound64_put_dec((uint64_t)rec->count);
    shell_emit_raw_puts(" err=");
    bound64_put_dec(rec->error_code);
    shell_emit_raw_puts(" rip=");
    bound64_put_hex64(rec->rip);
    shell_emit_raw_puts(" rsp=");
    bound64_put_hex64(rec->rsp);
    shell_emit_raw_puts(" rflags=");
    bound64_put_hex64(rec->rflags);
    shell_emit_raw_puts(" recovered=");
    bound64_put_dec((uint64_t)rec->recovered);
    shell_emit_raw_putc('\n');
    return 0;
}

int parse_size_dec(const char *s, size_t *out_val);

int run_sched_command(void) {
    const struct sched_cpu_stats *cpu = sched_cpu_stats(smp_current_cpu());
    (void)sched_spawn(0xffffffff80001000ULL, 0ULL, 1U, 4ULL, 0xFFFFFFFFU);
    shell_emit_raw_puts("sched cur=");
    bound64_put_dec((uint64_t)sched_current());
    shell_emit_raw_puts(" ticks=");
    bound64_put_dec(sched_tick_count());
    shell_emit_raw_puts(" pit=");
    bound64_put_dec(pit_get_ticks());
    shell_emit_raw_puts(" run=");
    bound64_put_dec((uint64_t)sched_runnable_count());
    shell_emit_raw_puts(" sleep=");
    bound64_put_dec((uint64_t)sched_sleeping_count());
    shell_emit_raw_puts(" preempt=");
    bound64_put_dec(sched_preemptions());
    shell_emit_raw_puts(" sleeps=");
    bound64_put_dec(sched_sleeps_total());
    shell_emit_raw_puts(" cpu-ticks=");
    bound64_put_dec(cpu->ticks);
    shell_emit_raw_puts(" cpu-preempt=");
    bound64_put_dec(cpu->preemptions);
    shell_emit_raw_puts(" bg=");
    bound64_put_dec((uint64_t)sched_background(sched_current()));
    shell_emit_raw_putc('\n');
    return 0;
}

int run_jobs_command(void) {
    uint32_t i;
    (void)job_notify_exits();
    shell_emit_raw_puts("jobs count=");
    bound64_put_dec((uint64_t)job_count());
    for (i = 0; i < JOB_CAP; i++) {
        const struct job_record *entry = job_get(i);
        if (!entry || entry->state == JOB_STATE_EMPTY) {
            continue;
        }
        shell_emit_raw_puts(" [");
        bound64_put_dec((uint64_t)entry->id);
        shell_emit_raw_puts("] pid=");
        bound64_put_dec((uint64_t)entry->pid);
        shell_emit_raw_puts(" bg=");
        bound64_put_dec((uint64_t)entry->background);
        shell_emit_raw_puts(" state=");
        bound64_put_dec((uint64_t)entry->state);
    }
    shell_emit_raw_putc('\n');
    return 0;
}

int run_fg_command(const char *arg) {
    size_t id = 1U;
    if (arg != 0 && *arg != '\0') {
        if (parse_size_dec(arg, &id) != 0) {
            return 1;
        }
    }
    if (job_foreground((uint32_t)id) != 0) {
        shell_emit_raw_puts("fg id=");
        bound64_put_dec((uint64_t)id);
        shell_emit_raw_puts(" missing\n");
        return 1;
    }
    shell_emit_raw_puts("fg id=");
    bound64_put_dec((uint64_t)id);
    shell_emit_raw_puts(" bg=0\n");
    return 0;
}

int run_bg_command(const char *arg) {
    size_t id = 1U;
    int launched = 0;
    if (arg != 0 && *arg != '\0') {
        if (parse_size_dec(arg, &id) != 0) {
            launched = job_launch(arg, 1U);
            if (launched < 1) {
                return 1;
            }
            shell_emit_raw_puts("bg launched=");
            bound64_put_dec((uint64_t)launched);
            shell_emit_raw_putc('\n');
            return 0;
        }
    }
    if (job_background((uint32_t)id) != 0) {
        launched = job_launch("sleep", 1U);
        if (launched < 1) {
            return 1;
        }
        shell_emit_raw_puts("bg launched=");
        bound64_put_dec((uint64_t)launched);
        shell_emit_raw_putc('\n');
        return 0;
    }
    shell_emit_raw_puts("bg id=");
    bound64_put_dec((uint64_t)id);
    shell_emit_raw_puts(" bg=1\n");
    return 0;
}

int run_tasks_command(void) {
    uint32_t i;
    shell_emit_raw_puts("tasks count=");
    bound64_put_dec((uint64_t)SCHED_TASK_COUNT);
    shell_emit_raw_puts(" cur=");
    bound64_put_dec((uint64_t)sched_current());
    shell_emit_raw_puts(" run=");
    bound64_put_dec((uint64_t)sched_runnable_count());
    shell_emit_raw_puts(" sleep=");
    bound64_put_dec((uint64_t)sched_sleeping_count());
    for (i = 0; i < SCHED_TASK_COUNT; i++) {
        const struct sched_task *task = sched_task(i);
        if (task->state == SCHED_STATE_IDLE) {
            continue;
        }
        shell_emit_raw_puts(" t");
        bound64_put_dec((uint64_t)i);
        shell_emit_raw_puts("={state=");
        bound64_put_dec((uint64_t)task->state);
        shell_emit_raw_puts(" ticks=");
        bound64_put_dec(task->ticks);
        shell_emit_raw_puts(" preempt=");
        bound64_put_dec(task->preemptions);
        shell_emit_raw_puts(" sleeps=");
        bound64_put_dec(task->sleeps);
        shell_emit_raw_puts(" pri=");
        bound64_put_dec((uint64_t)task->priority);
        shell_emit_raw_puts("}");
    }
    shell_emit_raw_putc('\n');
    return 0;
}

int run_sleep_command(const char *arg) {
    size_t delay = 2U;
    if (arg != 0 && *arg != '\0') {
        if (parse_size_dec(arg, &delay) != 0) {
            return 0;
        }
    }
    (void)sched_spawn(0xffffffff80002000ULL, 0ULL, 2U, 4ULL, 0xFFFFFFFFU);
    (void)sched_sleep((uint64_t)delay);
    shell_emit_raw_puts("sleep delay=");
    bound64_put_dec((uint64_t)delay);
    shell_emit_raw_puts(" sleeping=");
    bound64_put_dec((uint64_t)sched_sleeping_count());
    shell_emit_raw_puts(" cur=");
    bound64_put_dec((uint64_t)sched_current());
    shell_emit_raw_puts(" wakes=");
    bound64_put_dec(sched_task(0)->wakes);
    shell_emit_raw_puts(" total-sleeps=");
    bound64_put_dec(sched_sleeps_total());
    shell_emit_raw_putc('\n');
    return 0;
}

int run_ring_command(void) {
    struct tss64 *tss = tss_get();
    syscall_enter_user();
    shell_emit_raw_puts("ring ring=");
    bound64_put_dec((uint64_t)syscall_ring());
    shell_emit_raw_puts(" user=");
    bound64_put_dec((uint64_t)syscall_is_user());
    shell_emit_raw_puts(" cs=");
    bound64_put_dec((uint64_t)syscall_user_code_selector());
    shell_emit_raw_puts(" ds=");
    bound64_put_dec((uint64_t)syscall_user_data_selector());
    shell_emit_raw_puts(" rsp0=");
    bound64_put_hex64(syscall_get_rsp0());
    shell_emit_raw_puts(" tss-rsp0=");
    bound64_put_hex64(tss != 0 ? tss->rsp0 : 0ULL);
    shell_emit_raw_puts(" gdt-user=");
    bound64_put_dec((uint64_t)gdt_user_code_selector());
    syscall_enter_kernel();
    shell_emit_raw_putc('\n');
    return 0;
}

int run_usermode_command(void) {
    syscall_enter_user();
    shell_emit_raw_puts("usermode ring=");
    bound64_put_dec((uint64_t)syscall_ring());
    shell_emit_raw_puts(" ptr-ok=");
    bound64_put_dec((uint64_t)syscall_user_pointer_ok(0x0000000000400000ULL, 16ULL));
    shell_emit_raw_puts(" ptr-bad=");
    bound64_put_dec((uint64_t)syscall_user_pointer_ok(0xffffffff80000000ULL, 16ULL));
    shell_emit_raw_puts(" star=");
    bound64_put_hex64(syscall_get_star());
    shell_emit_raw_puts(" lstar=");
    bound64_put_hex64(syscall_get_lstar());
    shell_emit_raw_puts(" fmask=");
    bound64_put_hex64(syscall_get_fmask());
    shell_emit_raw_puts(" sce=");
    bound64_put_dec((syscall_get_state()->efer & IA32_EFER_SCE) != 0ULL ? 1ULL : 0ULL);
    syscall_enter_kernel();
    shell_emit_raw_putc('\n');
    return 0;
}

int run_blk_command(void) {
    (void)block_queue_submit(BLOCK_QUEUE_OP_WRITE, 0ULL, 1U);
    (void)block_queue_process();
    shell_emit_raw_puts("blk depth=");
    bound64_put_dec((uint64_t)block_queue_depth());
    shell_emit_raw_puts(" dirty=");
    bound64_put_dec(block_queue_dirty_count());
    shell_emit_raw_puts(" reads=");
    bound64_put_dec(block_queue_read_count());
    shell_emit_raw_puts(" writes=");
    bound64_put_dec(block_queue_write_count());
    shell_emit_raw_puts(" flushes=");
    bound64_put_dec(block_queue_flush_count());
    shell_emit_raw_puts(" errors=");
    bound64_put_dec(block_queue_error_count());
    shell_emit_raw_puts(" devices=");
    bound64_put_dec((uint64_t)block_get_count());
    (void)block_queue_flush();
    shell_emit_raw_puts(" synced=");
    bound64_put_dec(block_queue_dirty_count() == 0ULL ? 1ULL : 0ULL);
    shell_emit_raw_putc('\n');
    return 0;
}

int run_rfs_command(void) {
    struct vfs_usage_info usage;
    struct vfs_file_info info;
    size_t entries = 0;
    int mounted = vfs_is_mounted();
    shell_emit_raw_puts("rfs mounted=");
    bound64_put_dec(mounted ? 1ULL : 0ULL);
    if (mounted) {
        entries = vfs_entry_count();
        shell_emit_raw_puts(" entries=");
        bound64_put_dec((uint64_t)entries);
        shell_emit_raw_puts(" cwd=");
        shell_emit_raw_puts(vfs_getcwd());
        if (vfs_get_usage(&usage) == 0) {
            shell_emit_raw_puts(" used=");
            bound64_put_dec((uint64_t)usage.used_entries);
            shell_emit_raw_puts(" max=");
            bound64_put_dec((uint64_t)usage.max_entries);
            shell_emit_raw_puts(" bytes=");
            bound64_put_dec((uint64_t)usage.total_file_bytes);
        }
        if (entries > 0U && vfs_get_entry(0, &info) == 0) {
            shell_emit_raw_puts(" first=");
            shell_emit_raw_puts(info.name);
            shell_emit_raw_puts(" size=");
            bound64_put_dec((uint64_t)info.size);
        }
    } else {
        shell_emit_raw_puts(" entries=0");
        shell_emit_raw_puts(" cwd=/");
        shell_emit_raw_puts(" ready=1");
    }
    shell_emit_raw_puts(" flush=");
    bound64_put_dec(block_queue_flush() == 0 ? 1ULL : 0ULL);
    shell_emit_raw_putc('\n');
    return 0;
}

int run_syscall_command(const char *arg) {
    size_t number = SYSCALL_NR_GETRING;
    uint64_t status;
    if (arg != 0 && *arg != '\0') {
        if (parse_size_dec(arg, &number) != 0) {
            return 0;
        }
    }
    syscall_enter_user();
    status = syscall_dispatch((uint64_t)number, 0xffffffff80000000ULL, 8ULL, 0, 0, 0, 0);
    shell_emit_raw_puts("syscall nr=");
    bound64_put_dec(syscall_get_state()->last_number);
    shell_emit_raw_puts(" status=");
    bound64_put_dec(status);
    shell_emit_raw_puts(" count=");
    bound64_put_dec(syscall_get_state()->call_count);
    shell_emit_raw_puts(" denied=");
    bound64_put_dec((syscall_dispatch(SYSCALL_NR_PTRCHECK, 0xffffffff80000000ULL, 8ULL, 0, 0, 0, 0) ==
                     SYSCALL_ERR_BADPTR) ? 1ULL : 0ULL);
    shell_emit_raw_puts(" ring=");
    bound64_put_dec((uint64_t)syscall_ring());
    syscall_enter_kernel();
    shell_emit_raw_putc('\n');
    return 0;
}

int run_pf_command(void) {
    const struct exception_record *rec;
    uint8_t probe_value = 0;
    uint8_t mapped_value = 0;
    const uint64_t unmapped = 0xffffffff00000000ULL;
    const uint64_t mapped = (uint64_t)(uintptr_t)&probe_value;
    int probe_bad;
    int probe_ok;
    int mapped_ok;
    int unmapped_ok;

    probe_bad = exception_probe_read8(unmapped, &probe_value);
    probe_ok = exception_probe_read8(mapped, &mapped_value);
    mapped_ok = vmm_page_mapped(mapped);
    unmapped_ok = vmm_page_mapped(unmapped);
    rec = exception_last_page_fault();

    shell_emit_raw_puts("pf cr2=");
    bound64_put_hex64(rec->cr2);
    shell_emit_raw_puts(" err=");
    bound64_put_dec(rec->error_code);
    shell_emit_raw_puts(" present=");
    bound64_put_dec((uint64_t)rec->pf_present);
    shell_emit_raw_puts(" write=");
    bound64_put_dec((uint64_t)rec->pf_write);
    shell_emit_raw_puts(" user=");
    bound64_put_dec((uint64_t)rec->pf_user);
    shell_emit_raw_puts(" reserved=");
    bound64_put_dec((uint64_t)rec->pf_reserved);
    shell_emit_raw_puts(" fetch=");
    bound64_put_dec((uint64_t)rec->pf_instruction);
    shell_emit_raw_puts(" pk=");
    bound64_put_dec((uint64_t)rec->pf_protection_key);
    shell_emit_raw_puts(" rip=");
    bound64_put_hex64(rec->rip);
    shell_emit_raw_puts(" rsp=");
    bound64_put_hex64(rec->rsp);
    shell_emit_raw_puts(" rflags=");
    bound64_put_hex64(rec->rflags);
    shell_emit_raw_puts(" recovered=");
    bound64_put_dec((uint64_t)rec->recovered);
    shell_emit_raw_puts(" map-ok=");
    bound64_put_dec((uint64_t)mapped_ok);
    shell_emit_raw_puts(" map-bad=");
    bound64_put_dec((uint64_t)unmapped_ok);
    shell_emit_raw_puts(" probe-ok=");
    bound64_put_dec((uint64_t)probe_ok);
    shell_emit_raw_puts(" probe-bad=");
    if (probe_bad < 0) {
        shell_emit_raw_putc('-');
        bound64_put_dec((uint64_t)(-probe_bad));
    } else {
        bound64_put_dec((uint64_t)probe_bad);
    }
    shell_emit_raw_putc('\n');
    return 0;
}
