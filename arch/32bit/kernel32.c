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

static uint32_t g_reg32_cr3 = 0xC0000000u;
static uint32_t g_reg32_esp = 0xC00FF000u;
static uint64_t g_desc32_code = 0u;
static uint64_t g_desc32_data = 0u;
static char g_line32[128];
static size_t g_len32 = 0;
static int g_store32_session = 0;

static int eq32(const char *a, const char *b) {
    size_t i = 0;
    while (a && b && a[i] && b[i]) {
        if (a[i] != b[i]) {
            return 0;
        }
        i++;
    }
    return (a && b) ? (a[i] == b[i]) : 0;
}

static int starts32(const char *s, const char *p) {
    size_t i = 0;
    while (s && p && p[i]) {
        if (s[i] != p[i]) {
            return 0;
        }
        i++;
    }
    return p && p[i] == '\0';
}

static void print_ident32(void) {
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

static void put_hex32(uint32_t value) {
    static const char hex[] = "0123456789abcdef";
    unsigned int shift = 28U;
    for (;;) {
        console_putc(hex[(value >> shift) & 0xFU]);
        if (shift == 0U) {
            break;
        }
        shift -= 4U;
    }
}

static void init32_state(void) {
    g_reg32_cr3 = 0xC0000000u;
    g_reg32_esp = 0xC00FF000u;
    g_desc32_code = variant_descriptor_pack(0u, 0xFFFFFu, 0x9Au, 0xCu);
    g_desc32_data = variant_descriptor_pack(0u, 0xFFFFFu, 0x92u, 0xCu);
    g_len32 = 0;
    g_store32_session = 0;
    interrupt32_init();
    interrupt32_set_esp0(g_reg32_esp);
    sched32_init();
    priv32_init();
    blk32_init();
    net32_init();
    dma32_init();
    ipc32_init();
    core32_init();
    fb32_init();
}

static int auth32_execute(const char *line) {
    if (eq32(line, "whoami") || eq32(line, "id")) {
        console_puts("root\n");
        return 0;
    }
    return -1;
}

static int store32_execute(const char *line) {
    if (eq32(line, "exit") || eq32(line, "quit")) {
        g_store32_session = 0;
        return 0;
    }
    if (eq32(line, "list") || eq32(line, "check")) {
        console_puts("store32 idle\n");
        return 0;
    }
    (void)line;
    return -1;
}

static int parse32_u32(const char *s, uint32_t *out) {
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

static int builtin32_dispatch(const char *line) {
    if (eq32(line, "help")) {
        console_puts("arch width page32 map32 bound32 exc32 pf32 sched32 tick32 sleep32 bg32 jobs32 wait32 ring32 syscall32 blk32 fs32 net32 bus32 dma32 audit32 ipc32 sync32 drv32 core32 inv32 fb32 gpu32 type32 term32 search32 theme32 filter32 table32 store\n");
        return 0;
    }
    (void)line;
    return -1;
}

void shell_init(void) {
    init32_state();
    print_ident32();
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
    if (eq32(line, "net32")) {
        int sock;
        priv32_enter_kernel();
        (void)net32_queue_rx(32u);
        (void)net32_queue_tx(32u);
        (void)net32_process();
        sock = net32_socket_open(NET32_SOCK_UDP, 1234u, 0x0A000202u, 9u);
        console_puts("net32 rx=");
        console_put_dec(net32_rx_packets());
        console_puts(" tx=");
        console_put_dec(net32_tx_packets());
        console_puts(" link=");
        console_put_dec(net32_link_up());
        console_puts(" socks=");
        console_put_dec(net32_socket_count());
        console_puts(" ring=");
        console_put_dec(net32_ring_depth());
        console_puts(" status=");
        console_put_dec(net32_status());
        if (sock >= 0) {
            (void)net32_socket_close((uint32_t)sock);
        }
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "bus32")) {
        priv32_enter_kernel();
        (void)net32_bus_scan();
        (void)net32_tick();
        console_puts("bus32 pci=");
        console_put_dec(net32_pci_devices());
        console_puts(" ticks=");
        console_put_dec(net32_uptime_ticks());
        console_puts(" ipv4=");
        console_put_dec(net32_ipv4_addr());
        console_puts(" mac=");
        console_put_dec(net32_mac_lo());
        console_puts(" status=");
        console_put_dec(net32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "dma32")) {
        priv32_enter_kernel();
        (void)dma32_submit(0xC0001000u, 64u, DMA32_DIR_TO_DEV);
        (void)dma32_process();
        (void)pwr32_set_state(PWR32_S0);
        (void)pwr32_kick_watchdog();
        console_puts("dma32 ring=");
        console_put_dec(dma32_ring_depth());
        console_puts(" done=");
        console_put_dec(dma32_completed());
        console_puts(" power=");
        console_put_dec(pwr32_state());
        console_puts(" wdog=");
        console_put_dec(pwr32_watchdog());
        console_puts(" status=");
        console_put_dec(dma32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "audit32")) {
        priv32_enter_kernel();
        (void)audit32_record(AUDIT32_EVENT_POLICY, 7u);
        (void)audit32_record(AUDIT32_EVENT_DENY, PRIV32_STATUS_DENIED);
        console_puts("audit32 events=");
        console_put_dec(audit32_count());
        console_puts(" dropped=");
        console_put_dec(audit32_dropped());
        console_puts(" status=");
        console_put_dec(dma32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "ipc32")) {
        struct ipc32_message msg;
        priv32_enter_kernel();
        (void)ipc32_post(1u, 2u, 0x55AAu);
        (void)ipc32_take(2u, &msg);
        console_puts("ipc32 depth=");
        console_put_dec(ipc32_depth());
        console_puts(" seq=");
        console_put_dec(msg.sequence);
        console_puts(" tag=");
        console_put_dec(msg.tag);
        console_puts(" status=");
        console_put_dec(ipc32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "sync32")) {
        priv32_enter_kernel();
        (void)sync32_mutex_try(7u);
        (void)sync32_mutex_try(8u);
        (void)sync32_sem_wait();
        console_puts("sync32 held=");
        console_put_dec(sync32_mutex_held());
        console_puts(" contend=");
        console_put_dec(sync32_mutex_contention());
        console_puts(" waiters=");
        console_put_dec(sync32_mutex_waiters());
        console_puts(" sem=");
        console_put_dec(sync32_sem_count());
        (void)sync32_mutex_release(7u);
        (void)sync32_sem_post();
        console_puts(" free=");
        console_puts(sync32_mutex_held() == 0u ? "1" : "0");
        console_puts(" status=");
        console_put_dec(ipc32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "drv32")) {
        priv32_enter_kernel();
        (void)drv32_register("tty", 1u, 4u, 0u);
        (void)drv32_open("tty");
        console_puts("drv32 count=");
        console_put_dec(drv32_count());
        console_puts(" name=");
        console_puts(drv32_get(0)->name);
        console_puts(" opens=");
        console_put_dec(drv32_get(0)->opens);
        console_puts(" status=");
        console_put_dec(ipc32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "core32")) {
        priv32_enter_kernel();
        (void)core32_check();
        console_puts("core32 ok=");
        console_put_dec(core32_ok());
        console_puts(" faults=");
        console_put_dec(core32_faults());
        console_puts(" mask=");
        console_put_dec(core32_mask());
        console_puts(" tasks=");
        console_put_dec(SCHED32_TASK_COUNT);
        console_puts(" status=");
        console_put_dec(core32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "inv32")) {
        priv32_enter_kernel();
        (void)inv32_run();
        console_puts("inv32 ok=");
        console_put_dec(core32_ok());
        console_puts(" faults=");
        console_put_dec(core32_faults());
        console_puts(" status=");
        console_put_dec(core32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "fb32")) {
        priv32_enter_kernel();
        (void)fb32_set_mode(320u, 200u, FB32_FMT_XRGB8888);
        (void)fb32_set_clip(0u, 0u, 320u, 200u);
        (void)fb32_clear(0u);
        (void)fb32_fill(8u, 8u, 16u, 16u, 0x00FF00u);
        (void)fb32_blit(24u, 24u, 8u, 8u, 8u, 8u);
        console_puts("fb32 w=");
        console_put_dec(fb32_width());
        console_puts(" h=");
        console_put_dec(fb32_height());
        console_puts(" pitch=");
        console_put_dec(fb32_pitch());
        console_puts(" bpp=");
        console_put_dec(fb32_bpp());
        console_puts(" fills=");
        console_put_dec(fb32_fills());
        console_puts(" blits=");
        console_put_dec(fb32_blits());
        console_puts(" status=");
        console_put_dec(fb32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "gpu32")) {
        priv32_enter_kernel();
        (void)gpu32_set_color(0x00FFFFFFu);
        (void)gpu32_set_cursor(3u, 5u);
        console_puts("gpu32 active=");
        console_put_dec(gpu32_active());
        console_puts(" cmds=");
        console_put_dec(gpu32_commands());
        console_puts(" cursor=");
        console_put_dec(gpu32_cursor_row());
        console_puts(",");
        console_put_dec(gpu32_cursor_col());
        console_puts(" color=");
        console_put_dec(gpu32_color());
        console_puts(" status=");
        console_put_dec(fb32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "type32")) {
        priv32_enter_kernel();
        (void)fb32_set_mode(320u, 200u, FB32_FMT_XRGB8888);
        (void)fb32_set_clip(0u, 0u, 320u, 200u);
        (void)type32_set_glyph(8u, 8u);
        (void)type32_set_spacing(TYPE32_GAP_DEFAULT, TYPE32_WORD_DEFAULT, TYPE32_LEAD_DEFAULT);
        (void)type32_set_margins(TYPE32_MARGIN_DEFAULT, TYPE32_MARGIN_DEFAULT, 320u, 200u);
        (void)type32_set_colors(0x00FFFFFFu, 0u);
        (void)type32_plot_char(0u, 0u, 0);
        console_puts("type32 gw=");
        console_put_dec(type32_glyph_w());
        console_puts(" gh=");
        console_put_dec(type32_glyph_h());
        console_puts(" adv=");
        console_put_dec(type32_char_adv());
        console_puts(" gap=");
        console_put_dec(type32_char_gap());
        console_puts(" word=");
        console_put_dec(type32_word_gap());
        console_puts(" lead=");
        console_put_dec(type32_line_leading());
        console_puts(" pitch=");
        console_put_dec(fb32_pitch());
        console_puts(" off=");
        console_put_dec(fb32_pixel_offset(2u, 1u));
        console_puts(" glyphs=");
        console_put_dec(fb32_glyphs());
        console_puts(" status=");
        console_put_dec(fb32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "term32")) {
        uint32_t i;
        priv32_enter_kernel();
        (void)term32_set_flags(TERM32_FLAG_WRAP | TERM32_FLAG_SCROLL | TERM32_FLAG_ANSI);
        (void)term32_set_color(7u, 0u);
        (void)term32_clear();
        {
            uint32_t width = (uint32_t)(TERM32_COLS - (TERM32_PAD_X * 2u));
            if (width == 0u) {
                width = TERM32_COLS;
            }
            for (i = 0u; i < width; i++) {
                (void)term32_put('C');
            }
        }
        (void)term32_log(TERM32_LEVEL_ERROR, 3u);
        (void)drv32_register("term", 1u, 5u, 0u);
        console_puts("term32 wrap=");
        console_put_dec((term32_flags() & TERM32_FLAG_WRAP) != 0u ? 1u : 0u);
        console_puts(" scroll=");
        console_put_dec((term32_flags() & TERM32_FLAG_SCROLL) != 0u ? 1u : 0u);
        console_puts(" ansi=");
        console_put_dec((term32_flags() & TERM32_FLAG_ANSI) != 0u ? 1u : 0u);
        console_puts(" level=");
        console_put_dec(term32_level());
        console_puts(" dirty=");
        console_put_dec(term32_dirty_rows());
        console_puts(" wraps=");
        console_put_dec(term32_wraps());
        console_puts(" logs=");
        console_put_dec(term32_log_count());
        console_puts(" ch=");
        console_put_dec(term32_cell(TERM32_PAD_Y, TERM32_PAD_X)->ch);
        console_puts(" status=");
        console_put_dec(term32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "search32")) {
        uint32_t hits = 0;
        (void)term32_search(3u, &hits);
        console_puts("search32 hits=");
        console_put_dec(hits);
        console_puts(" logs=");
        console_put_dec(term32_log_count());
        console_puts(" status=");
        console_put_dec(term32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "theme32")) {
        (void)term32_set_theme(TERM32_THEME_DEFAULT);
        console_puts("theme32 id=");
        console_put_dec(term32_theme());
        console_puts(" ansi=");
        console_put_dec((term32_flags() & TERM32_FLAG_ANSI) != 0u ? 1u : 0u);
        console_puts(" fg=");
        console_put_dec(term32_fg());
        console_puts(" status=");
        console_put_dec(term32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "filter32")) {
        (void)term32_set_filter(TERM32_LEVEL_INFO);
        console_puts("filter32 min=");
        console_put_dec(term32_filter());
        console_puts(" tags=IDWETSF status=");
        console_put_dec(term32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "table32")) {
        console_puts("table32 pad=");
        console_put_dec(term32_table_pad(0u));
        console_puts(" progress=");
        console_put_dec(term32_progress(40u));
        console_puts(" status=");
        console_put_dec(term32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "bound32")) {
        arch_addr_t sample = 0xC0401080u;
        console_puts("align=");
        console_put_dec(variant_page_align(sample));
        console_puts(" pdi=");
        console_put_dec(variant_page_dir_index(sample));
        console_puts(" pti=");
        console_put_dec(variant_page_table_index(sample));
        console_puts(" off=");
        console_put_dec(variant_page_offset32(sample));
        console_puts(" desc=");
        console_puts(variant_descriptor_pack(0u, 0xFFFFFu, 0x9Au, 0xCu) != 0ull ? "1" : "0");
        console_puts(" gate=");
        console_puts(variant_gate_pack(0xC0001234u, 0x0008u, 0x8Eu) != 0ull ? "1" : "0");
        console_puts(" ext-ok=");
        console_puts(variant_extent_ok(ARCH_KERNEL_BASE, (uint64_t)ARCH_PAGE_SIZE) ? "1" : "0");
        console_puts(" ext-bad=");
        console_puts(variant_extent_ok(0xFFFFFFFFull, 0x10ull) ? "1" : "0");
        console_putc('\n');
        return 0;
    }
    if (g_store32_session) {
        if (eq32(line, "whoami") || eq32(line, "id") || starts32(line, "su ")) {
            return auth32_execute(line);
        }
        return store32_execute(line);
    }
    if (eq32(line, "whoami") || eq32(line, "id") || eq32(line, "user") ||
        starts32(line, "su ") || starts32(line, "user ") ||
        starts32(line, "chown ") || starts32(line, "chmod ")) {
        return auth32_execute(line);
    }
    if (eq32(line, "store") || eq32(line, "app store")) {
        g_store32_session = 1;
        return 0;
    }
    if (starts32(line, "store ")) {
        g_store32_session = 1;
        return store32_execute(line + 6);
    }
    return builtin32_dispatch(line);
}

void shell_handle_char(char c) {
    if (c == '\r' || c == '\n') {
        console_putc('\n');
        g_line32[g_len32] = '\0';
        shell_execute_line(g_line32);
        g_len32 = 0;
        console_puts(g_store32_session ? "store> " : "> ");
        return;
    }
    if (c == '\b' || c == 127) {
        if (g_len32 > 0) {
            g_len32--;
            console_puts("\b \b");
        }
        return;
    }
    if (g_len32 + 1 < sizeof(g_line32)) {
        g_line32[g_len32++] = c;
        console_putc(c);
    }
}

void kmain(void) {
    runtime_enable_fpu();
    uart16550_init(COM1_BASE_PORT);
    variant_boot_init();
    (void)variant_self_check_ok();
    uart16550_puts(COM1_BASE_PORT, "boot32: ");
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
