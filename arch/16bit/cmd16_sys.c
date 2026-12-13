#include "kernel16_internal.h"


int cmd16_sys(const char *line) {
    if (eq16(line, "arch") || eq16(line, "width")) {
        print_ident16();
        return 0;
    }
    if (eq16(line, "segs16")) {
        console_puts("ax=");
        console_put_dec(g_reg16_ax);
        console_puts(" ip=");
        console_put_dec(g_reg16_ip);
        console_puts(" si=");
        console_put_dec(g_reg16_si);
        console_puts(" para=");
        console_put_dec(variant_para_align16(g_reg16_si));
        console_puts(" cs:ip=");
        console_put_dec(variant_cs_ip(g_reg16_cs, g_reg16_ip));
        console_puts(" ds:si=");
        console_put_dec(variant_ds_si(g_reg16_ds, g_reg16_si));
        console_puts(" sp=");
        console_put_dec(g_reg16_sp);
        console_puts(" limit-ok=");
        console_puts(interrupt16_segment_limit_ok(g_reg16_cs, g_reg16_ip) ? "1" : "0");
        console_puts(" range-ok=");
        console_puts(interrupt16_linear_ok(variant_cs_ip(g_reg16_cs, g_reg16_ip)) ? "1" : "0");
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "step16")) {
        return 0;
    }
    if (starts16(line, "step16 ")) {
        uint32_t raw = 0;
        if (parse16_u32(line + 7, &raw) != 0) {
            return 0;
        }
        uint16_t d = variant_offset16(raw);
        if (d == 0u) {
            return 0;
        }
        g_reg16_ip = variant_offset16_add(g_reg16_ip, d);
        g_reg16_si = variant_para_align16(variant_offset16_add(g_reg16_si, d));
        g_reg16_ax = variant_mask16((uint32_t)g_reg16_ax + (uint32_t)d);
        return 0;
    }
    if (eq16(line, "vec16")) {
        struct interrupt16_entry entry = interrupt16_get_vector(EXC16_DIV);
        console_puts("vec16 count=");
        console_put_dec(interrupt16_vector_count());
        console_puts(" vector=");
        console_put_dec(EXC16_DIV);
        console_puts(" seg=");
        console_put_dec(entry.segment);
        console_puts(" off=");
        console_put_dec(entry.offset);
        console_puts(" linear=");
        console_put_dec(interrupt16_vector_linear(EXC16_DIV));
        console_puts(" limit-ok=");
        console_puts(interrupt16_segment_limit_ok(entry.segment, entry.offset) ? "1" : "0");
        console_puts(" range-ok=");
        console_puts(interrupt16_linear_ok(interrupt16_vector_linear(EXC16_DIV)) ? "1" : "0");
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "trap16")) {
        const struct exception16_record *rec;
        exception16_dispatch(EXC16_BP, g_reg16_cs, g_reg16_ip, 0x0000u, g_reg16_sp, 1);
        (void)exception16_probe_linear(0x100000u);
        rec = exception16_last_trap();
        console_puts("trap16 name=");
        console_puts(exception16_vector_name(rec->vector));
        console_puts(" vector=");
        console_put_dec(rec->vector);
        console_puts(" trap=");
        console_put_dec(rec->trap);
        console_puts(" cs=");
        console_put_dec(rec->cs);
        console_puts(" ip=");
        console_put_dec(rec->ip);
        console_puts(" ss=");
        console_put_dec(rec->ss);
        console_puts(" sp=");
        console_put_dec(rec->sp);
        console_puts(" linear=");
        console_put_dec(rec->linear);
        console_puts(" limit-ok=");
        console_put_dec(rec->limit_ok);
        console_puts(" range-ok=");
        console_put_dec(rec->range_ok);
        console_puts(" count=");
        console_put_dec(rec->count);
        console_puts(" recovered=");
        console_put_dec(exception16_last()->recovered);
        console_puts(" fault=");
        console_puts(exception16_vector_name(exception16_last()->vector));
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "sched16")) {
        (void)sched16_spawn(0x07C0u, 0x0100u, 0x0000u, 0x0400u, 0x1000u, 4u);
        console_puts("sched16 cur=");
        console_put_dec(sched16_current());
        console_puts(" ticks=");
        console_put_dec(sched16_tick_count());
        console_puts(" run=");
        console_put_dec(sched16_runnable_count());
        console_puts(" sleep=");
        console_put_dec(sched16_sleeping_count());
        console_puts(" preempt=");
        console_put_dec(sched16_preemptions());
        console_puts(" cs:ip=");
        console_put_dec(variant_cs_ip(sched16_task(sched16_current())->cs,
                                      sched16_task(sched16_current())->ip));
        console_puts(" sp=");
        console_put_dec(sched16_task(sched16_current())->sp);
        console_puts(" bg=");
        console_put_dec(sched16_background(sched16_current()));
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "bg16")) {
        int id = sched16_spawn_bg(0x07C0u, 0x0100u, 0x0000u, 0x0400u, 0x1000u, 4u);
        console_puts("bg16 id=");
        console_put_dec(id < 0 ? 65535u : (uint32_t)id);
        console_puts(" flag=");
        console_put_dec(id < 0 ? 0u : (uint32_t)sched16_background((uint8_t)id));
        console_puts(" stack=");
        console_put_dec(id < 0 ? 0u : (uint32_t)sched16_stack_ok((uint8_t)id));
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "jobs16")) {
        console_puts("jobs16 run=");
        console_put_dec(sched16_runnable_count());
        console_puts(" sleep=");
        console_put_dec(sched16_sleeping_count());
        console_puts(" blocked=");
        console_put_dec(sched16_blocked_count());
        console_puts(" exited=");
        console_put_dec(sched16_exited_count());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "wait16")) {
        int id = sched16_spawn(0x07C0u, 0x0100u, 0x0000u, 0x0400u, 0x1000u, 4u);
        uint16_t code = 0;
        if (id >= 1) {
            (void)sched16_exit_slot((uint8_t)id, 4U);
            (void)sched16_wait((uint8_t)id, &code);
            (void)sched16_reap((uint8_t)id);
        }
        console_puts("wait16 code=");
        console_put_dec(code);
        console_puts(" exited=");
        console_put_dec(sched16_exited_count());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "tick16")) {
        sched16_on_tick();
        console_puts("tick16 ticks=");
        console_put_dec(sched16_tick_count());
        console_puts(" cur=");
        console_put_dec(sched16_current());
        console_puts(" preempt=");
        console_put_dec(sched16_preemptions());
        console_puts(" task-ticks=");
        console_put_dec(sched16_task(sched16_current())->ticks);
        console_puts(" timer-vec=");
        console_put_dec(SCHED16_TIMER_VECTOR);
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "sleep16") || starts16(line, "sleep16 ")) {
        uint32_t raw = 2;
        if (starts16(line, "sleep16 ")) {
            if (parse16_u32(line + 8, &raw) != 0) {
                return 0;
            }
        }
        (void)sched16_spawn(0x07C0u, 0x0200u, 0x0000u, 0x0800u, 0x1000u, 4u);
        (void)sched16_sleep(variant_offset16(raw));
        console_puts("sleep16 delay=");
        console_put_dec(variant_offset16(raw));
        console_puts(" sleeping=");
        console_put_dec(sched16_sleeping_count());
        console_puts(" cur=");
        console_put_dec(sched16_current());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "priv16")) {
        priv16_enter_user();
        console_puts("priv16 tier=");
        console_put_dec(priv16_tier());
        console_puts(" user=");
        console_puts(priv16_is_user() ? "1" : "0");
        console_puts(" seg-ok=");
        console_puts(priv16_segment_allowed(0x07C0u, 0x0100u) ? "1" : "0");
        console_puts(" seg-bad=");
        console_puts(priv16_segment_allowed(0xA000u, 0x0000u) ? "1" : "0");
        console_puts(" svc=");
        console_puts(priv16_service_vector_ok() ? "1" : "0");
        console_puts(" far-bad=");
        console_puts(priv16_segment_allowed(0xFFFFu, 0xFFFFu) ? "1" : "0");
        priv16_enter_supervisor();
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "syscall16") || starts16(line, "syscall16 ")) {
        uint32_t number = PRIV16_SYSCALL_GETTIER;
        uint16_t status;
        if (starts16(line, "syscall16 ")) {
            if (parse16_u32(line + 10, &number) != 0) {
                return 0;
            }
        }
        priv16_enter_user();
        status = priv16_syscall(variant_offset16(number), 0x07C0u, 0x0100u);
        console_puts("syscall16 nr=");
        console_put_dec(priv16_last_number());
        console_puts(" status=");
        console_put_dec(status);
        console_puts(" count=");
        console_put_dec(priv16_syscall_count());
        console_puts(" denied=");
        console_puts((priv16_syscall(PRIV16_SYSCALL_READSEG, 0xA000u, 0x0000u) ==
                      PRIV16_STATUS_DENIED) ? "1" : "0");
        console_puts(" far-bad=");
        console_puts((priv16_syscall(PRIV16_SYSCALL_FARCHECK, 0xFFFFu, 0xFFFFu) ==
                      PRIV16_STATUS_BADSEG) ? "1" : "0");
        priv16_enter_supervisor();
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "blk16")) {
        uint8_t value = 0;
        uint16_t lba = blk16_lba_from_chs(0u, 0u, 1u);
        (void)blk16_write(lba, 0u, 0xA5u);
        (void)blk16_read(lba, 0u, &value);
        console_puts("blk16 sectors=");
        console_put_dec(blk16_sector_count());
        console_puts(" bytes=");
        console_put_dec(blk16_sector_bytes());
        console_puts(" lba=");
        console_put_dec(lba);
        console_puts(" value=");
        console_put_dec(value);
        console_puts(" dirty=");
        console_put_dec(blk16_dirty_mask());
        console_puts(" off-ok=");
        console_puts(blk16_offset_ok(511u) ? "1" : "0");
        console_puts(" off-bad=");
        console_puts(blk16_offset_ok(512u) ? "1" : "0");
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "sect16")) {
        uint16_t cyl = 0;
        uint16_t head = 0;
        uint16_t sector = 0;
        uint8_t buf[4];
        (void)blk16_chs_from_lba(1u, &cyl, &head, &sector);
        buf[0] = 0x11u;
        buf[1] = 0x22u;
        buf[2] = 0x33u;
        buf[3] = 0x44u;
        (void)blk16_write(1u, 0u, buf[0]);
        (void)blk16_flush();
        console_puts("sect16 cyl=");
        console_put_dec(cyl);
        console_puts(" head=");
        console_put_dec(head);
        console_puts(" sector=");
        console_put_dec(sector);
        console_puts(" dirty=");
        console_put_dec(blk16_dirty_mask());
        console_puts(" flushes=");
        console_put_dec(blk16_flush_count());
        console_puts(" writes=");
        console_put_dec(blk16_write_count());
        console_puts(" status=");
        console_put_dec(blk16_status());
        console_putc('\n');
        return 0;
    }
    return 1;
}
