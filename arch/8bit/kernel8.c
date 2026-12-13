#include "width.h"
#include "irq.h"
#include "sched.h"
#include "priv.h"
#include "blk.h"
#include "net.h"
#include "audit.h"
#include "ipc.h"
#include "coreinv.h"
#include "video.h"
#include "term.h"
#include "../variant.h"
#include "../../core/shell.h"
#include "../../drivers/serial/uart16550.h"
#include "../../drivers/console/console.h"
#include "../../mm/runtime.h"
#include <stddef.h>

static uint8_t g_reg8_accum = 0u;
static uint8_t g_reg8_bank = 0u;
static uint8_t g_reg8_sp = 0xFFu;
static uint8_t g_reg8_flags = 0u;
static uint8_t g_ram8[256];
static char g_line8[128];
static size_t g_len8 = 0;
static int g_store8_session = 0;

static int eq8(const char *a, const char *b) {
    size_t i = 0;
    while (a && b && a[i] && b[i]) {
        if (a[i] != b[i]) {
            return 0;
        }
        i++;
    }
    return (a && b) ? (a[i] == b[i]) : 0;
}

static int starts8(const char *s, const char *p) {
    size_t i = 0;
    while (s && p && p[i]) {
        if (s[i] != p[i]) {
            return 0;
        }
        i++;
    }
    return p && p[i] == '\0';
}

static void emit8_u8(uint8_t v) {
    console_put_dec((unsigned long long)v);
}

static void print_ident8(void) {
    console_puts("arch ");
    console_puts(variant_name());
    console_puts(" label ");
    console_puts(variant_label());
    console_puts(" profile ");
    console_puts(variant_profile());
    console_puts(" width ");
    console_put_dec(variant_width_bits());
    console_puts(" word ");
    console_put_dec(variant_word_bits());
    console_puts(" addr ");
    console_put_dec(variant_addr_bits());
    console_puts(" linked-width ");
    console_put_dec(variant_link_width());
    console_puts(" base ");
    console_put_dec(variant_kernel_base());
    console_puts(" self-ok ");
    console_puts(variant_self_check_ok() ? "yes" : "no");
    console_putc('\n');
}

static void init8_state(void) {
    g_reg8_accum = 0u;
    g_reg8_bank = 0u;
    g_reg8_sp = 0xFFu;
    g_reg8_flags = 0u;
    g_len8 = 0;
    g_store8_session = 0;
    for (size_t i = 0; i < sizeof(g_ram8); i++) {
        g_ram8[i] = 0u;
    }
    irq8_init();
    sched8_init();
    priv8_init();
    blk8_init();
    net8_init();
    audit8_init();
    ipc8_init();
    core8_init();
    vid8_init();
}

static int auth8_execute(const char *line) {
    if (eq8(line, "whoami") || eq8(line, "id")) {
        console_puts("root\n");
        return 0;
    }
    return -1;
}

static int store8_execute(const char *line) {
    if (eq8(line, "exit") || eq8(line, "quit")) {
        g_store8_session = 0;
        return 0;
    }
    if (eq8(line, "list") || eq8(line, "check")) {
        console_puts("store8 idle\n");
        return 0;
    }
    (void)line;
    return -1;
}

static int parse8_u16(const char *s, uint16_t *out) {
    uint32_t value = 0;
    int digits = 0;
    int hex = 0;
    if (!s || !out) {
        return -1;
    }
    while (*s == ' ') {
        s++;
    }
    if (!*s) {
        return -1;
    }
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        hex = 1;
        s += 2;
    }
    while (*s) {
        char c = *s;
        uint32_t digit;
        if (c >= '0' && c <= '9') {
            digit = (uint32_t)(c - '0');
        } else if (hex && c >= 'a' && c <= 'f') {
            digit = 10u + (uint32_t)(c - 'a');
        } else if (hex && c >= 'A' && c <= 'F') {
            digit = 10u + (uint32_t)(c - 'A');
        } else {
            break;
        }
        value = hex ? ((value << 4) | digit) : (value * 10u + digit);
        if (value > 0xFFFFu) {
            return -1;
        }
        digits++;
        s++;
    }
    if (digits == 0) {
        return -1;
    }
    *out = (uint16_t)value;
    return 0;
}

static int builtin8_dispatch(const char *line) {
    if (eq8(line, "help")) {
        console_puts("arch width regs8 load8 add8 sat8 bank8 bound8 irq8 sched8 tick8 sleep8 bg8 jobs8 wait8 priv8 syscall8 blk8 store8 net8 io8 pwr8 audit8 ipc8 sync8 con8 core8 inv8 vid8 glyph8 type8 term8 hint8 filter8 hist8 store\n");
        return 0;
    }
    (void)line;
    return -1;
}

void shell_init(void) {
    init8_state();
    print_ident8();
    console_puts("> ");
}

int shell_set_var(const char *name, const char *value) {
    (void)name;
    (void)value;
    return -1;
}

const char *shell_get_var(const char *name) {
    (void)name;
    return "";
}

int shell_set_alias(const char *name, const char *expansion) {
    (void)name;
    (void)expansion;
    return -1;
}

const char *shell_get_alias(const char *name) {
    (void)name;
    return NULL;
}

int shell_source_script(const char *path) {
    (void)path;
    return -1;
}

void shell_emit_raw_putc(char c) {
    console_putc(c);
}

void shell_emit_raw_puts(const char *s) {
    console_puts(s);
}

void shell_emit_raw_put_dec(unsigned long long val) {
    console_put_dec(val);
}

int shell_is_capturing(void) {
    return 0;
}

int shell_execute_line(const char *line) {
    if (!line) {
        return 0;
    }
    while (*line == ' ') {
        line++;
    }
    if (!*line) {
        return 0;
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
    if (eq8(line, "net8")) {
        uint8_t value = 0;
        (void)net8_push_rx(0x41u);
        (void)net8_push_tx(0x42u);
        (void)net8_pop_rx(&value);
        console_puts("net8 rx=");
        emit8_u8(net8_rx_count());
        console_puts(" tx=");
        emit8_u8(net8_tx_count());
        console_puts(" frame=");
        emit8_u8(net8_frame_len());
        console_puts(" lsr=");
        emit8_u8(net8_line_status());
        console_puts(" value=");
        emit8_u8(value);
        console_puts(" status=");
        emit8_u8(net8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "io8")) {
        (void)net8_tick();
        (void)net8_command_step();
        console_puts("io8 uptime=");
        emit8_u8(net8_uptime());
        console_puts(" cmds=");
        emit8_u8(net8_command_count());
        console_puts(" bank-ok=");
        console_puts(priv8_bank_allowed(g_reg8_bank) ? "1" : "0");
        console_puts(" port-ok=");
        console_puts(priv8_port_allowed(0x3Fu) ? "1" : "0");
        console_puts(" status=");
        emit8_u8(net8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "pwr8")) {
        (void)pwr8_enter_idle();
        (void)pwr8_enter_low();
        (void)pwr8_enter_active();
        console_puts("pwr8 state=");
        emit8_u8(pwr8_state());
        console_puts(" events=");
        emit8_u8(audit8_event_count());
        console_puts(" last=");
        emit8_u8(audit8_last_event());
        console_puts(" status=");
        emit8_u8(audit8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "audit8")) {
        uint8_t buf[4];
        uint8_t sum;
        buf[0] = 0x11u;
        buf[1] = 0x22u;
        buf[2] = 0x33u;
        buf[3] = 0x44u;
        sum = audit8_checksum(buf, 4u);
        (void)audit8_record(AUDIT8_EVENT_CHECK);
        console_puts("audit8 sum=");
        emit8_u8(sum);
        console_puts(" events=");
        emit8_u8(audit8_event_count());
        console_puts(" last=");
        emit8_u8(audit8_last_event());
        console_puts(" bank-ok=");
        console_puts(priv8_bank_allowed(1u) ? "1" : "0");
        console_puts(" status=");
        emit8_u8(audit8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "ipc8")) {
        uint8_t value = 0;
        (void)ipc8_post(0x5Au);
        (void)ipc8_signal_raise();
        (void)ipc8_take(&value);
        console_puts("ipc8 mail=");
        emit8_u8(value);
        console_puts(" signal=");
        emit8_u8(ipc8_signal());
        console_puts(" status=");
        emit8_u8(ipc8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "sync8")) {
        (void)sync8_try_lock(1u);
        (void)sync8_try_lock(2u);
        console_puts("sync8 held=");
        emit8_u8(sync8_held());
        console_puts(" owner=");
        emit8_u8(sync8_owner());
        console_puts(" contend=");
        emit8_u8(sync8_contention());
        (void)sync8_unlock(1u);
        console_puts(" free=");
        emit8_u8(sync8_held() == 0u ? 1u : 0u);
        console_puts(" status=");
        emit8_u8(ipc8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "con8")) {
        (void)con8_set_echo(CON8_ECHO_ON);
        (void)con8_set_verbosity(CON8_VERB_NORMAL);
        (void)con8_put('\n');
        (void)con8_put('x');
        (void)con8_put('y');
        console_puts("con8 echo=");
        emit8_u8(con8_echo());
        console_puts(" verb=");
        emit8_u8(con8_verbosity());
        console_puts(" line=");
        emit8_u8(con8_line_len());
        console_puts(" status=");
        emit8_u8(ipc8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "core8")) {
        (void)core8_check();
        console_puts("core8 ok=");
        emit8_u8(core8_ok());
        console_puts(" faults=");
        emit8_u8(core8_faults());
        console_puts(" mask=");
        emit8_u8(core8_mask());
        console_puts(" slots=");
        emit8_u8(SCHED8_SLOT_COUNT);
        console_puts(" status=");
        emit8_u8(core8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "inv8")) {
        (void)inv8_run();
        console_puts("inv8 ok=");
        emit8_u8(core8_ok());
        console_puts(" faults=");
        emit8_u8(core8_faults());
        console_puts(" status=");
        emit8_u8(core8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "vid8")) {
        (void)vid8_clear(0x07u);
        (void)vid8_set_cursor(0u, 0u);
        (void)vid8_set_palette(2u);
        (void)vid8_put_glyph('K', 0x1Fu);
        console_puts("vid8 rows=");
        emit8_u8(vid8_rows());
        console_puts(" cols=");
        emit8_u8(vid8_cols());
        console_puts(" cursor=");
        emit8_u8(vid8_cursor_row());
        console_puts(",");
        emit8_u8(vid8_cursor_col());
        console_puts(" pal=");
        emit8_u8(vid8_palette_index());
        console_puts(" ch=");
        emit8_u8(vid8_cell(0u, 0u)->ch);
        console_puts(" status=");
        emit8_u8(vid8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "glyph8")) {
        (void)glyph8_set_size(8u, 8u);
        console_puts("glyph8 w=");
        emit8_u8(glyph8_width());
        console_puts(" h=");
        emit8_u8(glyph8_height());
        console_puts(" status=");
        emit8_u8(vid8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "type8")) {
        (void)glyph8_set_size(8u, 8u);
        (void)type8_set_spacing(TYPE8_GAP_DEFAULT, TYPE8_WORD_DEFAULT, TYPE8_LINE_DEFAULT);
        (void)type8_set_origin(TYPE8_ORIGIN_X_DEFAULT, TYPE8_ORIGIN_Y_DEFAULT);
        console_puts("type8 gw=");
        emit8_u8(glyph8_width());
        console_puts(" gh=");
        emit8_u8(glyph8_height());
        console_puts(" gap=");
        emit8_u8(type8_char_gap());
        console_puts(" word=");
        emit8_u8(type8_word_gap());
        console_puts(" line=");
        emit8_u8(type8_line_step());
        console_puts(" origin=");
        emit8_u8(type8_origin_x());
        console_puts(",");
        emit8_u8(type8_origin_y());
        console_puts(" step=");
        emit8_u8(type8_char_step());
        console_puts(" stride=");
        emit8_u8(type8_stride());
        console_puts(" idx=");
        emit8_u8(vid8_cell_index(1u, 2u));
        console_puts(" off=");
        emit8_u8(vid8_cell_offset(1u, 2u));
        console_puts(" status=");
        emit8_u8(vid8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "term8")) {
        uint8_t i;
        (void)term8_set_flags(TERM8_FLAG_WRAP | TERM8_FLAG_SCROLL);
        (void)term8_clear();
        (void)term8_set_level(TERM8_LEVEL_INFO);
        {
            uint8_t width = (uint8_t)(TERM8_COLS - (TERM8_PAD_X * 2u));
            if (width == 0u) {
                width = TERM8_COLS;
            }
            for (i = 0u; i < width; i++) {
                (void)term8_put('A');
            }
        }
        (void)term8_log(TERM8_LEVEL_WARN, 1u);
        console_puts("term8 wrap=");
        emit8_u8((uint8_t)((term8_flags() & TERM8_FLAG_WRAP) != 0u ? 1u : 0u));
        console_puts(" scroll=");
        emit8_u8((uint8_t)((term8_flags() & TERM8_FLAG_SCROLL) != 0u ? 1u : 0u));
        console_puts(" level=");
        emit8_u8(term8_level());
        console_puts(" cursor=");
        emit8_u8(term8_cursor_row());
        console_puts(",");
        emit8_u8(term8_cursor_col());
        console_puts(" wraps=");
        emit8_u8(term8_wraps());
        console_puts(" scrolls=");
        emit8_u8(term8_scrolls());
        console_puts(" ch=");
        emit8_u8(term8_cell(TERM8_PAD_Y, TERM8_PAD_X)->ch);
        console_puts(" status=");
        emit8_u8(term8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "hint8") || starts8(line, "hint8 ")) {
        uint8_t hits = 0;
        uint8_t prefix = 't';
        if (starts8(line, "hint8 ") && line[6] != '\0') {
            prefix = (uint8_t)line[6];
        }
        (void)term8_hint(prefix, &hits);
        (void)term8_hist_push(prefix);
        console_puts("hint8 hits=");
        emit8_u8(hits);
        console_puts(" tag=");
        console_putc((char)term8_tag(term8_level()));
        console_puts(" filter=");
        emit8_u8(term8_filter());
        console_puts(" status=");
        emit8_u8(term8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "filter8")) {
        (void)term8_set_filter(TERM8_LEVEL_INFO);
        console_puts("filter8 min=");
        emit8_u8(term8_filter());
        console_puts(" tags=IWE status=");
        emit8_u8(term8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "hist8")) {
        console_puts("hist8 count=");
        emit8_u8(term8_hist_count());
        console_puts(" last=");
        emit8_u8(term8_hist_last());
        console_puts(" status=");
        emit8_u8(term8_status());
        console_putc('\n');
        return 0;
    }
    if (g_store8_session) {
        if (eq8(line, "whoami") || eq8(line, "id") || starts8(line, "su ")) {
            return auth8_execute(line);
        }
        return store8_execute(line);
    }
    if (eq8(line, "whoami") || eq8(line, "id") || eq8(line, "user") ||
        starts8(line, "su ") || starts8(line, "user ") ||
        starts8(line, "chown ") || starts8(line, "chmod ")) {
        return auth8_execute(line);
    }
    if (eq8(line, "store") || eq8(line, "app store")) {
        g_store8_session = 1;
        return 0;
    }
    if (starts8(line, "store ")) {
        g_store8_session = 1;
        return store8_execute(line + 6);
    }
    return builtin8_dispatch(line);
}

void shell_handle_char(char c) {
    if (c == '\r' || c == '\n') {
        console_putc('\n');
        g_line8[g_len8] = '\0';
        shell_execute_line(g_line8);
        g_len8 = 0;
        console_puts(g_store8_session ? "store> " : "> ");
        return;
    }
    if (c == '\b' || c == 127) {
        if (g_len8 > 0) {
            g_len8--;
            console_puts("\b \b");
        }
        return;
    }
    if (g_len8 + 1 < sizeof(g_line8)) {
        g_line8[g_len8++] = c;
        console_putc(c);
    }
}

void kmain(void) {
    runtime_enable_fpu();
    uart16550_init(COM1_BASE_PORT);
    variant_boot_init();
    (void)variant_self_check_ok();
    uart16550_puts(COM1_BASE_PORT, "boot8: ");
    uart16550_puts(COM1_BASE_PORT, variant_name());
    uart16550_puts(COM1_BASE_PORT, " (");
    uart16550_puts(COM1_BASE_PORT, variant_profile());
    uart16550_puts(COM1_BASE_PORT, ")\n");
    console_init(0xE6EDF3U, 0x141820U);
    shell_init();
    for (;;) {
        char c;
        if (uart16550_try_getc(COM1_BASE_PORT, &c)) {
            shell_handle_char(c);
        }
    }
}
