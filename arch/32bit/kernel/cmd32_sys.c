#include "kernel32_internal.h"


int cmd32_sys(const char *line) {
    if (eq32(line, "arch") || eq32(line, "width")) {
        print_ident32();
        return 0;
    }
    if (eq32(line, "page32")) {
        uint32_t sample = g_reg32_cr3 | 0x080u;
        uint32_t aligned = variant_page_align(sample);
        console_puts("cr3=");
        console_put_dec(g_reg32_cr3);
        console_puts(" aligned=");
        console_put_dec(aligned);
        console_puts(" pdi=");
        console_put_dec(variant_page_dir_index(aligned));
        console_puts(" pti=");
        console_put_dec(variant_page_table_index(aligned));
        console_puts(" off=");
        console_put_dec(variant_page_offset32(sample));
        console_puts(" esp=");
        console_put_dec(g_reg32_esp);
        console_puts(" desc=");
        console_put_dec(g_desc32_code ^ g_desc32_data);
        console_puts(" gate=");
        console_put_dec(variant_gate_pack(0xC0001234u, 0x0008u, 0x8Eu) != 0ull ? 1ull : 0ull);
        console_puts(" idt=");
        console_put_dec(interrupt32_gate_count());
        console_puts(" esp0=");
        console_put_dec(interrupt32_get_esp0());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "exc32")) {
        const struct exception32_record *rec = exception32_last();
        arch_descriptor_t gate = interrupt32_get_gate(rec->vector);
        console_puts("exc32 name=");
        console_puts(exception32_vector_name(rec->vector));
        console_puts(" vector=");
        console_put_dec(rec->vector);
        console_puts(" count=");
        console_put_dec(rec->count);
        console_puts(" err=");
        console_put_dec(rec->error_code);
        console_puts(" eip=");
        put_hex32(rec->eip);
        console_puts(" esp=");
        put_hex32(rec->esp);
        console_puts(" eflags=");
        put_hex32(rec->eflags);
        console_puts(" recovered=");
        console_put_dec(rec->recovered);
        console_puts(" int=");
        console_put_dec((uint64_t)interrupt32_gate_is_interrupt(gate));
        console_puts(" trap=");
        console_put_dec((uint64_t)interrupt32_gate_is_trap(interrupt32_get_gate(EXC32_BP)));
        console_puts(" task=");
        console_put_dec((uint64_t)interrupt32_gate_is_task(interrupt32_get_gate(EXC32_DF)));
        console_puts(" present=");
        console_put_dec((uint64_t)interrupt32_gate_present(interrupt32_get_gate(EXC32_PF)));
        console_puts(" dpl=");
        console_put_dec((uint64_t)interrupt32_gate_dpl(interrupt32_get_gate(EXC32_DE)));
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "pf32")) {
        const struct exception32_record *rec;
        uint8_t probe_value = 0;
        uint8_t mapped_value = 0;
        const uint32_t unmapped = 0x00001000u;
        const uint32_t mapped = 0xC0001080u;
        int probe_bad;
        int probe_ok;
        probe_bad = exception32_probe_read8(unmapped, &probe_value);
        probe_ok = exception32_probe_read8(mapped, &mapped_value);
        rec = exception32_last_page_fault();
        console_puts("pf32 cr2=");
        put_hex32(rec->cr2);
        console_puts(" err=");
        console_put_dec(rec->error_code);
        console_puts(" present=");
        console_put_dec(rec->pf_present);
        console_puts(" write=");
        console_put_dec(rec->pf_write);
        console_puts(" user=");
        console_put_dec(rec->pf_user);
        console_puts(" reserved=");
        console_put_dec(rec->pf_reserved);
        console_puts(" fetch=");
        console_put_dec(rec->pf_instruction);
        console_puts(" eip=");
        put_hex32(rec->eip);
        console_puts(" esp=");
        put_hex32(rec->esp);
        console_puts(" eflags=");
        put_hex32(rec->eflags);
        console_puts(" recovered=");
        console_put_dec(rec->recovered);
        console_puts(" pdi=");
        console_put_dec(variant_page_dir_index(rec->cr2));
        console_puts(" pti=");
        console_put_dec(variant_page_table_index(rec->cr2));
        console_puts(" off=");
        console_put_dec(variant_page_offset32(rec->cr2));
        console_puts(" align=");
        put_hex32(variant_page_align(rec->cr2));
        console_puts(" probe-ok=");
        console_put_dec((uint64_t)probe_ok);
        console_puts(" probe-bad=");
        if (probe_bad < 0) {
            console_putc('-');
            console_put_dec((uint64_t)(-probe_bad));
        } else {
            console_put_dec((uint64_t)probe_bad);
        }
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "map32")) {
        return 0;
    }
    if (starts32(line, "map32 ")) {
        uint32_t add_off = 0;
        if (parse32_u32(line + 6, &add_off) != 0) {
            return 0;
        }
        if (add_off == 0u) {
            return 0;
        }
        g_reg32_cr3 = variant_page_align(variant_mask32((uint64_t)g_reg32_cr3 + (uint64_t)add_off));
        return 0;
    }
    if (eq32(line, "sched32")) {
        (void)sched32_spawn(0xC0003000u, 0xC00FE000u, g_reg32_cr3, 1u, 4u);
        console_puts("sched32 cur=");
        console_put_dec(sched32_current());
        console_puts(" ticks=");
        console_put_dec(sched32_tick_count());
        console_puts(" run=");
        console_put_dec(sched32_runnable_count());
        console_puts(" sleep=");
        console_put_dec(sched32_sleeping_count());
        console_puts(" preempt=");
        console_put_dec(sched32_preemptions());
        console_puts(" eip=");
        put_hex32(sched32_task(sched32_current())->eip);
        console_puts(" esp0=");
        put_hex32(interrupt32_get_esp0());
        console_puts(" pri=");
        console_put_dec(sched32_task(sched32_current())->priority);
        console_puts(" bg=");
        console_put_dec(sched32_background(sched32_current()));
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "bg32")) {
        int id = sched32_spawn_bg(0xC0003000u, 0xC00FE000u, g_reg32_cr3, 1u, 4u);
        console_puts("bg32 id=");
        console_put_dec(id < 0 ? 0xFFFFFFFFu : (uint32_t)id);
        console_puts(" flag=");
        console_put_dec(id < 0 ? 0u : sched32_background((uint8_t)id));
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "jobs32")) {
        console_puts("jobs32 run=");
        console_put_dec(sched32_runnable_count());
        console_puts(" sleep=");
        console_put_dec(sched32_sleeping_count());
        console_puts(" blocked=");
        console_put_dec(sched32_blocked_count());
        console_puts(" exited=");
        console_put_dec(sched32_exited_count());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "wait32")) {
        int id = sched32_spawn(0xC0003000u, 0xC00FE000u, g_reg32_cr3, 1u, 4u);
        uint32_t code = 0;
        if (id >= 1) {
            (void)sched32_exit_slot((uint8_t)id, 5U);
            (void)sched32_wait((uint8_t)id, &code);
            (void)sched32_reap((uint8_t)id);
        }
        console_puts("wait32 code=");
        console_put_dec(code);
        console_puts(" exited=");
        console_put_dec(sched32_exited_count());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "tick32")) {
        sched32_on_tick();
        console_puts("tick32 ticks=");
        console_put_dec(sched32_tick_count());
        console_puts(" cur=");
        console_put_dec(sched32_current());
        console_puts(" preempt=");
        console_put_dec(sched32_preemptions());
        console_puts(" task-ticks=");
        console_put_dec(sched32_task(sched32_current())->ticks);
        console_puts(" timer-vec=");
        console_put_dec(SCHED32_TIMER_VECTOR);
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "sleep32") || starts32(line, "sleep32 ")) {
        uint32_t raw = 2u;
        if (starts32(line, "sleep32 ")) {
            if (parse32_u32(line + 8, &raw) != 0) {
                return 0;
            }
        }
        (void)sched32_spawn(0xC0004000u, 0xC00FD000u, g_reg32_cr3, 2u, 4u);
        (void)sched32_sleep(raw);
        console_puts("sleep32 delay=");
        console_put_dec(raw);
        console_puts(" sleeping=");
        console_put_dec(sched32_sleeping_count());
        console_puts(" cur=");
        console_put_dec(sched32_current());
        console_puts(" wake=");
        console_put_dec(sched32_task(0)->wake_tick);
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "ring32")) {
        priv32_enter_user();
        console_puts("ring32 ring=");
        console_put_dec(priv32_ring());
        console_puts(" user=");
        console_puts(priv32_is_user() ? "1" : "0");
        console_puts(" dpl=");
        console_put_dec(priv32_descriptor_dpl(priv32_user_code_descriptor()));
        console_puts(" cs=");
        console_put_dec(priv32_user_code_selector());
        console_puts(" ds=");
        console_put_dec(priv32_user_data_selector());
        console_puts(" esp0=");
        put_hex32(priv32_get_esp0());
        console_puts(" page-user=");
        console_puts(priv32_page_user_allowed(priv32_page_flags_user(PRIV32_PAGE_PRESENT)) ? "1" : "0");
        console_puts(" kern-deny=");
        console_puts(priv32_address_user_ok(0xC0001000u) ? "1" : "0");
        priv32_enter_kernel();
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "syscall32") || starts32(line, "syscall32 ")) {
        uint32_t number = PRIV32_SYSCALL_GETRING;
        uint32_t status;
        if (starts32(line, "syscall32 ")) {
            if (parse32_u32(line + 10, &number) != 0) {
                return 0;
            }
        }
        priv32_enter_user();
        status = priv32_syscall(number, 0xC0001000u, PRIV32_PAGE_PRESENT);
        console_puts("syscall32 nr=");
        console_put_dec(priv32_last_number());
        console_puts(" status=");
        console_put_dec(status);
        console_puts(" count=");
        console_put_dec(priv32_syscall_count());
        console_puts(" denied=");
        console_puts((priv32_syscall(PRIV32_SYSCALL_PAGECHECK, 0xC0001000u, PRIV32_PAGE_PRESENT) ==
                      PRIV32_STATUS_DENIED) ? "1" : "0");
        console_puts(" vec=");
        console_put_dec(PRIV32_SYSCALL_VECTOR);
        console_puts(" dpl=");
        console_put_dec(interrupt32_gate_dpl(interrupt32_get_gate(PRIV32_SYSCALL_VECTOR)));
        priv32_enter_kernel();
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "blk32")) {
        priv32_enter_kernel();
        (void)blk32_submit(BLK32_OP_WRITE, 0u, 1u);
        (void)blk32_process();
        console_puts("blk32 sectors=");
        console_put_dec(blk32_sector_count());
        console_puts(" bytes=");
        console_put_dec(blk32_sector_bytes());
        console_puts(" depth=");
        console_put_dec(blk32_queue_depth());
        console_puts(" dirty=");
        console_put_dec(blk32_dirty_mask());
        console_puts(" writes=");
        console_put_dec(blk32_write_count());
        console_puts(" reads=");
        console_put_dec(blk32_read_count());
        console_puts(" status=");
        console_put_dec(blk32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "fs32")) {
        uint8_t data[4];
        uint32_t got = 0;
        struct fs32_entry info;
        priv32_enter_kernel();
        data[0] = 0x11u;
        data[1] = 0x22u;
        data[2] = 0x33u;
        data[3] = 0x44u;
        (void)fs32_create("demo", 1u);
        (void)fs32_write("demo", data, 4u);
        (void)fs32_read("demo", data, 4u, &got);
        (void)fs32_stat("demo", &info);
        console_puts("fs32 entries=");
        console_put_dec(fs32_entry_count());
        console_puts(" size=");
        console_put_dec(info.size);
        console_puts(" got=");
        console_put_dec(got);
        console_puts(" name=");
        console_puts(info.name);
        console_puts(" dirty=");
        console_put_dec(blk32_dirty_mask());
        (void)fs32_remove("demo");
        console_puts(" removed=");
        console_put_dec(fs32_entry_count());
        console_putc('\n');
        return 0;
    }
    return 1;
}
