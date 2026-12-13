#include "kernel8_internal.h"


int cmd8_sys(const char *line) {
    if (!line) {
        return 1;
    }
    if (eq8(line, "arch") || eq8(line, "width")) {
        print_ident8();
        return 0;
    }
    if (eq8(line, "regs8")) {
        console_puts("a=");
        emit8_u8(g_reg8_accum);
        console_puts(" bank=");
        emit8_u8(g_reg8_bank);
        console_puts(" off=");
        emit8_u8(variant_bank_offset(g_reg8_accum));
        console_puts(" compose=");
        console_put_dec((unsigned long long)variant_bank_compose(g_reg8_bank, g_reg8_accum));
        console_puts(" sp=");
        emit8_u8(g_reg8_sp);
        console_puts(" flags=");
        emit8_u8(g_reg8_flags);
        console_puts(" irq-bank=");
        emit8_u8(irq8_bank_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "load8") || eq8(line, "add8") || eq8(line, "sat8") || eq8(line, "bank8")) {
        return 0;
    }
    if (starts8(line, "load8 ")) {
        uint16_t raw = 0;
        if (parse8_u16(line + 6, &raw) != 0) {
            return 0;
        }
        uint8_t v = variant_word_narrow(raw);
        g_reg8_accum = v;
        variant_bus_write8(g_ram8, variant_zero_page_offset(g_reg8_accum), v);
        g_reg8_flags = (g_reg8_accum == 0u) ? 1u : 0u;
        return 0;
    }
    if (starts8(line, "add8 ")) {
        uint16_t raw = 0;
        if (parse8_u16(line + 5, &raw) != 0) {
            return 0;
        }
        g_reg8_accum = variant_add8_wrap(g_reg8_accum, variant_word_narrow(raw));
        g_reg8_flags = (g_reg8_accum == 0u) ? 1u : 0u;
        return 0;
    }
    if (starts8(line, "sat8 ")) {
        uint16_t raw = 0;
        if (parse8_u16(line + 5, &raw) != 0) {
            return 0;
        }
        g_reg8_accum = variant_add8_sat(g_reg8_accum, variant_word_narrow(raw));
        g_reg8_flags = (g_reg8_accum == 0u) ? 1u : 0u;
        return 0;
    }
    if (starts8(line, "bank8 ")) {
        uint16_t raw = 0;
        if (parse8_u16(line + 6, &raw) != 0) {
            return 0;
        }
        g_reg8_bank = variant_bank_select((arch_bank_t)variant_mask8(raw));
        return 0;
    }
    if (eq8(line, "bound8")) {
        console_puts("zp-ok=");
        console_puts(variant_is_zero_page(0x80u) ? "1" : "0");
        console_puts(" zp-bad=");
        console_puts(variant_is_zero_page(0x100u) ? "1" : "0");
        console_puts(" ext-ok=");
        console_puts(variant_extent_ok(0x10ull, 0x10ull) ? "1" : "0");
        console_puts(" ext-bad=");
        console_puts(variant_extent_ok(0xF0ull, 0x20ull) ? "1" : "0");
        console_puts(" wrap=");
        emit8_u8(variant_add8_wrap(0xF0u, 0x20u));
        console_puts(" sat=");
        emit8_u8(variant_add8_sat(0xF0u, 0x20u));
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "irq8")) {
        irq8_set_bank_status(g_reg8_bank);
        irq8_raise(IRQ8_TIMER);
        irq8_raise(IRQ8_BANK);
        console_puts("irq8 pending=");
        emit8_u8(irq8_pending_mask());
        console_puts(" enable=");
        emit8_u8(irq8_enable_mask());
        console_puts(" bank=");
        emit8_u8(irq8_bank_status());
        console_puts(" timer=");
        console_puts(irq8_pending(IRQ8_TIMER) ? "1" : "0");
        console_puts(" line-bank=");
        console_puts(irq8_pending(IRQ8_BANK) ? "1" : "0");
        console_puts(" masked=");
        console_puts(irq8_masked(IRQ8_SERIAL) ? "1" : "0");
        irq8_mask(IRQ8_SERIAL);
        console_puts(" serial-mask=");
        console_puts(irq8_masked(IRQ8_SERIAL) ? "1" : "0");
        irq8_unmask(IRQ8_SERIAL);
        irq8_clear(IRQ8_TIMER);
        console_puts(" cleared=");
        console_puts(irq8_pending(IRQ8_TIMER) ? "0" : "1");
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "sched8")) {
        (void)sched8_spawn(2U);
        console_puts("sched8 cur=");
        emit8_u8(sched8_current());
        console_puts(" ticks=");
        emit8_u8(sched8_tick_count());
        console_puts(" epoch=");
        emit8_u8(sched8_tick_epoch());
        console_puts(" run=");
        emit8_u8(sched8_runnable_count());
        console_puts(" sleep=");
        emit8_u8(sched8_sleeping_count());
        console_puts(" preempt=");
        emit8_u8(sched8_preemptions());
        console_puts(" slots=");
        emit8_u8(SCHED8_SLOT_COUNT);
        console_puts(" bg=");
        emit8_u8(sched8_background(sched8_current()));
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "bg8")) {
        int id = sched8_spawn_bg(2U);
        console_puts("bg8 id=");
        emit8_u8(id < 0 ? 255u : (uint8_t)id);
        console_puts(" flag=");
        emit8_u8(id < 0 ? 0u : sched8_background((uint8_t)id));
        console_puts(" run=");
        emit8_u8(sched8_runnable_count());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "jobs8")) {
        console_puts("jobs8 run=");
        emit8_u8(sched8_runnable_count());
        console_puts(" sleep=");
        emit8_u8(sched8_sleeping_count());
        console_puts(" blocked=");
        emit8_u8(sched8_blocked_count());
        console_puts(" exited=");
        emit8_u8(sched8_exited_count());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "wait8")) {
        int id = sched8_spawn(2U);
        uint8_t code = 0;
        if (id >= 1) {
            (void)sched8_exit_slot((uint8_t)id, 3U);
            (void)sched8_wait((uint8_t)id, &code);
            (void)sched8_reap((uint8_t)id);
        }
        console_puts("wait8 code=");
        emit8_u8(code);
        console_puts(" exited=");
        emit8_u8(sched8_exited_count());
        console_puts(" blocked=");
        emit8_u8(sched8_blocked_count());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "tick8")) {
        sched8_on_tick();
        console_puts("tick8 ticks=");
        emit8_u8(sched8_tick_count());
        console_puts(" epoch=");
        emit8_u8(sched8_tick_epoch());
        console_puts(" cur=");
        emit8_u8(sched8_current());
        console_puts(" preempt=");
        emit8_u8(sched8_preemptions());
        console_puts(" task-ticks=");
        emit8_u8(sched8_task(sched8_current())->ticks);
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "sleep8") || starts8(line, "sleep8 ")) {
        uint16_t raw = 2;
        if (starts8(line, "sleep8 ")) {
            if (parse8_u16(line + 7, &raw) != 0) {
                return 0;
            }
        }
        (void)sched8_spawn(2U);
        (void)sched8_sleep(variant_word_narrow(raw));
        console_puts("sleep8 delay=");
        emit8_u8(variant_word_narrow(raw));
        console_puts(" sleeping=");
        emit8_u8(sched8_sleeping_count());
        console_puts(" cur=");
        emit8_u8(sched8_current());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "priv8")) {
        priv8_enter_user();
        console_puts("priv8 mode=");
        emit8_u8(priv8_mode());
        console_puts(" user=");
        console_puts(priv8_is_user() ? "1" : "0");
        console_puts(" port-low=");
        console_puts(priv8_port_allowed(0x01u) ? "1" : "0");
        console_puts(" port-hi=");
        console_puts(priv8_port_allowed(0x20u) ? "1" : "0");
        console_puts(" zp-low=");
        console_puts(priv8_zero_page_allowed(0x10u) ? "1" : "0");
        console_puts(" zp-hi=");
        console_puts(priv8_zero_page_allowed(0x90u) ? "1" : "0");
        console_puts(" bank-ok=");
        console_puts(priv8_bank_allowed(0x02u) ? "1" : "0");
        console_puts(" bank-bad=");
        console_puts(priv8_bank_allowed(0x10u) ? "1" : "0");
        priv8_enter_kernel();
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "syscall8") || starts8(line, "syscall8 ")) {
        uint16_t number = PRIV8_SYSCALL_GETMODE;
        uint16_t arg = 0x01u;
        uint8_t status;
        if (starts8(line, "syscall8 ")) {
            if (parse8_u16(line + 9, &number) != 0) {
                return 0;
            }
        }
        priv8_enter_user();
        status = priv8_syscall(variant_word_narrow(number), variant_word_narrow(arg));
        console_puts("syscall8 nr=");
        emit8_u8(priv8_last_number());
        console_puts(" arg=");
        emit8_u8(priv8_last_arg());
        console_puts(" status=");
        emit8_u8(status);
        console_puts(" count=");
        emit8_u8(priv8_syscall_count());
        console_puts(" denied=");
        console_puts((status == PRIV8_STATUS_DENIED ||
                      priv8_syscall(PRIV8_SYSCALL_READ_PORT, 0x01u) == PRIV8_STATUS_DENIED) ? "1" : "0");
        priv8_enter_kernel();
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "blk8")) {
        uint8_t value = 0;
        (void)blk8_write(0u, 0u, 0xA5u);
        (void)blk8_read(0u, 0u, &value);
        console_puts("blk8 sectors=");
        emit8_u8(blk8_sector_count());
        console_puts(" bytes=");
        emit8_u8(blk8_sector_bytes());
        console_puts(" value=");
        emit8_u8(value);
        console_puts(" dirty=");
        emit8_u8(blk8_dirty_mask());
        console_puts(" reads=");
        emit8_u8(blk8_read_count());
        console_puts(" writes=");
        emit8_u8(blk8_write_count());
        console_puts(" status=");
        emit8_u8(blk8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "store8")) {
        uint8_t value = 0;
        (void)blk8_write(1u, 2u, 0x5Au);
        (void)blk8_read(1u, 2u, &value);
        (void)blk8_erase(1u);
        (void)blk8_read(1u, 2u, &value);
        (void)blk8_flush();
        console_puts("store8 erased=");
        emit8_u8(value);
        console_puts(" erases=");
        emit8_u8(blk8_erase_count());
        console_puts(" dirty=");
        emit8_u8(blk8_dirty_mask());
        console_puts(" status=");
        emit8_u8(blk8_status());
        console_puts(" bank=");
        emit8_u8(irq8_bank_status());
        console_putc('\n');
        return 0;
    }
    return 1;
}
