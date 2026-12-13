#include "width.h"
#include "interrupt.h"
#include "sched.h"
#include "priv.h"
#include "blk.h"
#include "net.h"
#include "dma.h"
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

static uint16_t g_reg16_ax = 0u;
static uint16_t g_reg16_cs = 0x07C0u;
static uint16_t g_reg16_ip = 0x0000u;
static uint16_t g_reg16_ds = 0x1000u;
static uint16_t g_reg16_si = 0x0000u;
static uint16_t g_reg16_sp = 0xFFFEu;
static char g_line16[128];
static size_t g_len16 = 0;
static int g_store16_session = 0;

static int eq16(const char *a, const char *b) {
    size_t i = 0;
    while (a && b && a[i] && b[i]) {
        if (a[i] != b[i]) {
            return 0;
        }
        i++;
    }
    return (a && b) ? (a[i] == b[i]) : 0;
}

static int starts16(const char *s, const char *p) {
    size_t i = 0;
    while (s && p && p[i]) {
        if (s[i] != p[i]) {
            return 0;
        }
        i++;
    }
    return p && p[i] == '\0';
}

static void print_ident16(void) {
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

static void init16_state(void) {
    g_reg16_ax = 0u;
    g_reg16_cs = 0x07C0u;
    g_reg16_ip = 0x0000u;
    g_reg16_ds = 0x1000u;
    g_reg16_si = 0x0000u;
    g_reg16_sp = 0xFFFEu;
    g_len16 = 0;
    g_store16_session = 0;
    interrupt16_init();
    sched16_init();
    priv16_init();
    blk16_init();
    net16_init();
    dma16_init();
    ipc16_init();
    core16_init();
    vid16_init();
}

static int auth16_execute(const char *line) {
    if (eq16(line, "whoami") || eq16(line, "id")) {
        console_puts("root\n");
        return 0;
    }
    return -1;
}

static int store16_execute(const char *line) {
    if (eq16(line, "exit") || eq16(line, "quit")) {
        g_store16_session = 0;
        return 0;
    }
    if (eq16(line, "list") || eq16(line, "check")) {
        console_puts("store16 idle\n");
        return 0;
    }
    (void)line;
    return -1;
}

static int parse16_u32(const char *s, uint32_t *out) {
    uint64_t value = 0;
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
        uint64_t digit;
        if (c >= '0' && c <= '9') {
            digit = (uint64_t)(c - '0');
        } else if (hex && c >= 'a' && c <= 'f') {
            digit = 10ull + (uint64_t)(c - 'a');
        } else if (hex && c >= 'A' && c <= 'F') {
            digit = 10ull + (uint64_t)(c - 'A');
        } else {
            break;
        }
        value = hex ? ((value << 4) | digit) : (value * 10ull + digit);
        if (value > 0xFFFFFFFFull) {
            return -1;
        }
        digits++;
        s++;
    }
    if (digits == 0) {
        return -1;
    }
    *out = (uint32_t)value;
    return 0;
}

static int builtin16_dispatch(const char *line) {
    if (eq16(line, "help")) {
        console_puts("arch width segs16 step16 bound16 vec16 trap16 sched16 tick16 sleep16 bg16 jobs16 wait16 priv16 syscall16 blk16 sect16 net16 time16 dma16 audit16 ipc16 sync16 tty16 core16 inv16 vid16 mode16 type16 term16 hint16 filter16 hist16 table16 store\n");
        return 0;
    }
    (void)line;
    return -1;
}

void shell_init(void) {
    init16_state();
    print_ident16();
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
    if (eq16(line, "net16")) {
        (void)net16_queue_frame(8u, 0x0001u);
        (void)net16_send_frame();
        console_puts("net16 len=");
        console_put_dec(net16_frame_length());
        console_puts(" seq=");
        console_put_dec(net16_sequence());
        console_puts(" flags=");
        console_put_dec(net16_flags());
        console_puts(" rx=");
        console_put_dec(net16_rx_count());
        console_puts(" tx=");
        console_put_dec(net16_tx_count());
        console_puts(" range-ok=");
        console_puts(net16_buffer_ok(0x10000UL, 16u) ? "1" : "0");
        console_puts(" range-bad=");
        console_puts(net16_buffer_ok(0xFFFF0UL, 32u) ? "1" : "0");
        console_puts(" status=");
        console_put_dec(net16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "time16")) {
        (void)net16_tick();
        (void)net16_rtc_step(3u);
        console_puts("time16 ticks=");
        console_put_dec(net16_tick_count());
        console_puts(" rtc=");
        console_put_dec(net16_rtc_seconds());
        console_puts(" status=");
        console_put_dec(net16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "dma16")) {
        (void)dma16_setup(0u, 0x1000u, 0x0100u, 8u, DMA16_DIR_WRITE);
        (void)dma16_start(0u);
        console_puts("dma16 channels=");
        console_put_dec(dma16_channel_count());
        console_puts(" xfers=");
        console_put_dec(dma16_transfer_count());
        console_puts(" range-ok=");
        console_puts(dma16_range_ok(0x1000u, 0x0000u, 16u) ? "1" : "0");
        console_puts(" range-bad=");
        console_puts(dma16_range_ok(0xFFFFu, 0xFFF0u, 32u) ? "1" : "0");
        console_puts(" status=");
        console_put_dec(dma16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "audit16")) {
        uint8_t buf[4];
        uint16_t sum;
        buf[0] = 0x01u;
        buf[1] = 0x02u;
        buf[2] = 0x03u;
        buf[3] = 0x04u;
        sum = audit16_checksum(buf, 4u);
        console_puts("audit16 sum=");
        console_put_dec(sum);
        console_puts(" events=");
        console_put_dec(audit16_event_count());
        console_puts(" last=");
        console_put_dec(audit16_last_event());
        console_puts(" status=");
        console_put_dec(dma16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "ipc16")) {
        struct ipc16_slot slot;
        (void)ipc16_send(1u, 2u, 9u, 4u);
        (void)ipc16_recv(2u, &slot);
        console_puts("ipc16 depth=");
        console_put_dec(ipc16_depth());
        console_puts(" code=");
        console_put_dec(slot.code);
        console_puts(" len=");
        console_put_dec(slot.length);
        console_puts(" range-ok=");
        console_puts(ipc16_range_ok(0x1000u, 0x0000u, 8u) ? "1" : "0");
        console_puts(" status=");
        console_put_dec(ipc16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "sync16")) {
        (void)sync16_mutex_acquire(3u);
        (void)sync16_mutex_acquire(4u);
        (void)sync16_sem_wait();
        console_puts("sync16 held=");
        console_put_dec(sync16_mutex_held());
        console_puts(" contend=");
        console_put_dec(sync16_mutex_contention());
        console_puts(" sem=");
        console_put_dec(sync16_sem_count());
        (void)sync16_mutex_release(3u);
        (void)sync16_sem_post();
        console_puts(" free=");
        console_puts(sync16_mutex_held() == 0u ? "1" : "0");
        console_puts(" status=");
        console_put_dec(ipc16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "tty16")) {
        (void)tty16_set_mode(TTY16_MODE_COOKED);
        (void)tty16_set_echo(TTY16_ECHO_ON);
        (void)tty16_set_cols(80u);
        console_puts("tty16 mode=");
        console_put_dec(tty16_mode());
        console_puts(" echo=");
        console_put_dec(tty16_echo());
        console_puts(" cols=");
        console_put_dec(tty16_cols());
        console_puts(" status=");
        console_put_dec(ipc16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "core16")) {
        (void)core16_check();
        console_puts("core16 ok=");
        console_put_dec(core16_ok());
        console_puts(" faults=");
        console_put_dec(core16_faults());
        console_puts(" mask=");
        console_put_dec(core16_mask());
        console_puts(" tasks=");
        console_put_dec(SCHED16_TASK_COUNT);
        console_puts(" status=");
        console_put_dec(core16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "inv16")) {
        (void)inv16_run();
        console_puts("inv16 ok=");
        console_put_dec(core16_ok());
        console_puts(" faults=");
        console_put_dec(core16_faults());
        console_puts(" status=");
        console_put_dec(core16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "vid16")) {
        (void)vid16_set_mode(VID16_MODE_TEXT80);
        (void)vid16_set_page(0u);
        (void)vid16_set_cursor(2u, 4u);
        (void)vid16_set_attribute(0x1Fu);
        (void)vid16_write_char('V');
        console_puts("vid16 mode=");
        console_put_dec(vid16_mode());
        console_puts(" rows=");
        console_put_dec(vid16_rows());
        console_puts(" cols=");
        console_put_dec(vid16_cols());
        console_puts(" page=");
        console_put_dec(vid16_page());
        console_puts(" cursor=");
        console_put_dec(vid16_cursor_row());
        console_puts(",");
        console_put_dec(vid16_cursor_col());
        console_puts(" range-ok=");
        console_puts(vid16_range_ok(0xB800u, 0x0000u, 160u) ? "1" : "0");
        console_puts(" status=");
        console_put_dec(vid16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "mode16")) {
        (void)mode16_set(VID16_MODE_TEXT40);
        console_puts("mode16 mode=");
        console_put_dec(mode16_get());
        console_puts(" cols=");
        console_put_dec(vid16_cols());
        console_puts(" status=");
        console_put_dec(vid16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "type16")) {
        (void)type16_set_glyph(8u, 8u);
        (void)type16_set_spacing(TYPE16_GAP_DEFAULT, TYPE16_WORD_DEFAULT, TYPE16_LINE_DEFAULT);
        (void)type16_set_margin(TYPE16_MARGIN_X_DEFAULT, TYPE16_MARGIN_Y_DEFAULT);
        console_puts("type16 gw=");
        console_put_dec(type16_glyph_w());
        console_puts(" gh=");
        console_put_dec(type16_glyph_h());
        console_puts(" adv=");
        console_put_dec(type16_char_adv());
        console_puts(" gap=");
        console_put_dec(type16_char_gap());
        console_puts(" word=");
        console_put_dec(type16_word_adv());
        console_puts(" line=");
        console_put_dec(type16_line_adv());
        console_puts(" margin=");
        console_put_dec(type16_margin_x());
        console_puts(",");
        console_put_dec(type16_margin_y());
        console_puts(" range-ok=");
        console_puts(vid16_range_ok(0xB800u, 0x0000u, 160u) ? "1" : "0");
        console_puts(" status=");
        console_put_dec(vid16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "term16")) {
        uint16_t i;
        (void)term16_set_flags(TERM16_FLAG_WRAP | TERM16_FLAG_SCROLL);
        (void)term16_clear();
        (void)term16_set_level(TERM16_LEVEL_INFO);
        {
            uint16_t width = (uint16_t)(TERM16_COLS - (TERM16_PAD_X * 2u));
            if (width == 0u) {
                width = TERM16_COLS;
            }
            for (i = 0u; i < width; i++) {
                (void)term16_put('B');
            }
        }
        (void)term16_log(TERM16_LEVEL_DEBUG, 2u);
        console_puts("term16 wrap=");
        console_put_dec((term16_flags() & TERM16_FLAG_WRAP) != 0u ? 1u : 0u);
        console_puts(" scroll=");
        console_put_dec((term16_flags() & TERM16_FLAG_SCROLL) != 0u ? 1u : 0u);
        console_puts(" level=");
        console_put_dec(term16_level());
        console_puts(" cursor=");
        console_put_dec(term16_cursor_row());
        console_puts(",");
        console_put_dec(term16_cursor_col());
        console_puts(" wraps=");
        console_put_dec(term16_wraps());
        console_puts(" seg=");
        console_put_dec(term16_segment());
        console_puts(" ch=");
        console_put_dec(term16_cell(TERM16_PAD_Y, TERM16_PAD_X)->ch);
        console_puts(" status=");
        console_put_dec(term16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "hint16") || starts16(line, "hint16 ")) {
        uint16_t hits = 0;
        uint16_t prefix = 't';
        if (starts16(line, "hint16 ") && line[7] != '\0') {
            prefix = (uint16_t)(uint8_t)line[7];
        }
        (void)term16_complete(prefix, &hits);
        (void)term16_hist_push(prefix);
        console_puts("hint16 hits=");
        console_put_dec(hits);
        console_puts(" tag=");
        console_putc((char)term16_tag(term16_level()));
        console_puts(" filter=");
        console_put_dec(term16_filter());
        console_puts(" status=");
        console_put_dec(term16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "filter16")) {
        (void)term16_set_filter(TERM16_LEVEL_INFO);
        console_puts("filter16 min=");
        console_put_dec(term16_filter());
        console_puts(" tags=IDWET status=");
        console_put_dec(term16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "hist16")) {
        console_puts("hist16 count=");
        console_put_dec(term16_hist_count());
        console_puts(" last=");
        console_put_dec(term16_hist_last());
        console_puts(" status=");
        console_put_dec(term16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "table16")) {
        console_puts("table16 pad=");
        console_put_dec(term16_table_pad(0u));
        console_puts(" cols=");
        console_put_dec(term16_cols());
        console_puts(" status=");
        console_put_dec(term16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "bound16")) {
        arch_offset_t wrap = variant_offset16_add(0xFFF0u, 0x0020u);
        console_puts("wrap=");
        console_put_dec(wrap);
        console_puts(" para=");
        console_put_dec(variant_para_align16(0x0013u));
        console_puts(" align=");
        console_put_dec(variant_align16_up(0x0013u));
        console_puts(" csip=");
        console_put_dec(variant_cs_ip(0x07C0u, 0x0100u));
        console_puts(" dssi=");
        console_put_dec(variant_ds_si(0x1000u, wrap));
        console_puts(" ext-ok=");
        console_puts(variant_extent_ok(0x1000ull, 0x0020ull) ? "1" : "0");
        console_puts(" ext-bad=");
        console_puts(variant_extent_ok(0xFFF0ull, 0x0020ull) ? "1" : "0");
        console_puts(" real-ok=");
        console_puts(interrupt16_linear_ok(0xFFFFFu) ? "1" : "0");
        console_puts(" real-bad=");
        console_puts(interrupt16_linear_ok(0x100000u) ? "1" : "0");
        console_putc('\n');
        return 0;
    }
    if (g_store16_session) {
        if (eq16(line, "whoami") || eq16(line, "id") || starts16(line, "su ")) {
            return auth16_execute(line);
        }
        return store16_execute(line);
    }
    if (eq16(line, "whoami") || eq16(line, "id") || eq16(line, "user") ||
        starts16(line, "su ") || starts16(line, "user ") ||
        starts16(line, "chown ") || starts16(line, "chmod ")) {
        return auth16_execute(line);
    }
    if (eq16(line, "store") || eq16(line, "app store")) {
        g_store16_session = 1;
        return 0;
    }
    if (starts16(line, "store ")) {
        g_store16_session = 1;
        return store16_execute(line + 6);
    }
    return builtin16_dispatch(line);
}

void shell_handle_char(char c) {
    if (c == '\r' || c == '\n') {
        console_putc('\n');
        g_line16[g_len16] = '\0';
        shell_execute_line(g_line16);
        g_len16 = 0;
        console_puts(g_store16_session ? "store> " : "> ");
        return;
    }
    if (c == '\b' || c == 127) {
        if (g_len16 > 0) {
            g_len16--;
            console_puts("\b \b");
        }
        return;
    }
    if (g_len16 + 1 < sizeof(g_line16)) {
        g_line16[g_len16++] = c;
        console_putc(c);
    }
}

void kmain(void) {
    runtime_enable_fpu();
    uart16550_init(COM1_BASE_PORT);
    variant_boot_init();
    (void)variant_self_check_ok();
    uart16550_puts(COM1_BASE_PORT, "boot16: ");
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
