#include "shell.h"
#include "../arch/x86_64/pit.h"
#include "../arch/x86_64/exception.h"
#include "../block/block.h"
#include "../block/queue.h"
#include "../drivers/console/console.h"
#include "../drivers/pci/pci.h"
#include "../drivers/storage/ahci.h"
#include "../fs/vfs.h"
#include "../net/net.h"
#include "../net/diag.h"
#include "../drivers/bus/bus.h"
#include "../drivers/bus/rtc.h"
#include "store.h"
#include "auth.h"
#include "smp.h"
#include "sched.h"
#include "process.h"
#include "job.h"
#include "syscall.h"
#include "memory.h"
#include "gpu.h"
#include "dma.h"
#include "audit.h"
#include "ipc.h"
#include "syncprim.h"
#include "coreinv.h"
#include "condiag.h"
#include "textmetric.h"
#include "termout.h"
#include "klog.h"
#include "termlog.h"
#include "termsess.h"
#include "termdiag.h"
#include "termhelp.h"
#include "../drivers/devreg.h"
#include "../arch/x86_64/gdt.h"
#include "../arch/x86_64/tss.h"
#include "../mm/pmm.h"
#include "../mm/vmm.h"
#include "../arch/variant.h"

#define SHELL_LINE_MAX 128U
#define SHELL_CAT_BUF_MAX 4096U
#define SHELL_STAGE_MAX 128U
#define SHELL_HISTORY_MAX 16U
#define SHELL_ENV_MAX 16U
#define SHELL_ENV_NAME_MAX 32U
#define SHELL_ENV_VAL_MAX 64U
#define SHELL_ALIAS_MAX 16U
#define SHELL_ALIAS_NAME_MAX 24U
#define SHELL_ALIAS_VAL_MAX 80U
#define SHELL_SCRIPT_DEPTH_MAX 4U
#define SHELL_TEXT_LINES_MAX 64U
#define SHELL_TEXT_LINE_MAX 160U
#define SHELL_ALIASES_FILE "/aliases.cfg"

static spinlock_t shell_lock;

enum chain_op {
    CHAIN_END = 0,
    CHAIN_SEQ = 1,
    CHAIN_AND = 2
};

enum redirect_mode {
    REDIRECT_NONE = 0,
    REDIRECT_WRITE = 1,
    REDIRECT_APPEND = 2
};

enum entry_filter_mode {
    FILTER_ALL = 0,
    FILTER_FILE = 1,
    FILTER_DIR = 2
};

enum entry_sort_mode {
    SORT_NONE = 0,
    SORT_NAME = 1,
    SORT_SIZE = 2
};

enum esc_state {
    ESC_NONE = 0,
    ESC_BRACKET = 1
};

enum shell_color_role {
    COLOR_DEFAULT = 0,
    COLOR_COMMAND = 1,
    COLOR_FLAG = 2,
    COLOR_DATA = 3,
    COLOR_OK = 4,
    COLOR_WARN = 5,
    COLOR_ERROR = 6
};

struct list_options {
    enum entry_filter_mode filter;
    enum entry_sort_mode sort;
    char prefix[VFS_NAME_MAX];
};

struct find_options {
    enum entry_filter_mode filter;
    enum entry_sort_mode sort;
    char prefix[VFS_NAME_MAX];
    char name_substr[VFS_NAME_MAX];
};

struct shell_env_entry {
    char name[SHELL_ENV_NAME_MAX];
    char value[SHELL_ENV_VAL_MAX];
    int active;
};

struct shell_alias_entry {
    char name[SHELL_ALIAS_NAME_MAX];
    char expansion[SHELL_ALIAS_VAL_MAX];
    int active;
};

static char line_buffer[SHELL_LINE_MAX];
static unsigned int line_length = 0;
static unsigned int cursor_pos = 0;
static enum esc_state escape_state = ESC_NONE;

static char history_entries[SHELL_HISTORY_MAX][SHELL_LINE_MAX];
static size_t history_count = 0;
static int history_nav_index = -1;
static char continue_buffer[SHELL_LINE_MAX];
static unsigned int continue_length = 0;
static int history_search_active = 0;

static struct shell_env_entry env_table[SHELL_ENV_MAX];
static struct shell_alias_entry alias_table[SHELL_ALIAS_MAX];
static unsigned int script_depth = 0;

static char capture_buffer[SHELL_CAT_BUF_MAX];
static size_t capture_length = 0;
static int capture_active = 0;
static int plain_output = 0;

static char pipe_input_buffer[SHELL_CAT_BUF_MAX];
static size_t pipe_input_length = 0;
static int pipe_input_active = 0;
static int shell_last_status = 0;

static enum shell_color_role active_color_role = COLOR_DEFAULT;

static const char *const shell_command_names[] = {
    "help",
    "uptime",
    "ticks",
    "meminfo",
    "pci",
    "disks",
    "readtest",
    "ls",
    "find",
    "repeat",
    "history",
    "set",
    "env",
    "alias",
    "unalias",
    "source",
    "stat",
    "cat",
    "write",
    "append",
    "truncate",
    "rm",
    "cp",
    "mv",
    "compress",
    "decompress",
    "mkdir",
    "rmdir",
    "cd",
    "pwd",
    "df",
    "grep",
    "head",
    "tail",
    "wc",
    "sort",
    "uniq",
    "net",
    "bus",
    "time",
    "status",
    "dma",
    "audit",
    "ipc",
    "sync",
    "drv",
    "coreinv",
    "inv",
    "con",
    "type",
    "term",
    "klog",
    "man",
    "theme",
    "hsearch",
    "tty",
    "split",
    "top",
    "cpuinfo",
    "memview",
    "fsview",
    "netstat",
    "dmesg",
    "perf",
    "memory",
    "memtest",
    "store",
    "app",
    "clear",
    "whoami",
    "id",
    "user",
    "su",
    "chmod",
    "chown",
    "cpu",
    "smp",
    "mem",
    "gpu",
    "arch",
    "width",
    "bound64",
    "exc",
    "pf",
    "sched",
    "tasks",
    "sleep",
    "jobs",
    "fg",
    "bg",
    "ring",
    "usermode",
    "syscall",
    "blk",
    "rfs"
};

#define SHELL_COMMAND_COUNT (sizeof(shell_command_names) / sizeof(shell_command_names[0]))

static const char *color_role_seq(enum shell_color_role role) {
    if (role == COLOR_COMMAND) {
        return "\x1b[38;2;121;192;255m";
    }
    if (role == COLOR_FLAG) {
        return "\x1b[38;2;210;153;34m";
    }
    if (role == COLOR_DATA) {
        return "\x1b[38;2;126;231;135m";
    }
    if (role == COLOR_OK) {
        return "\x1b[38;2;63;185;80m";
    }
    if (role == COLOR_WARN) {
        return "\x1b[38;2;210;153;34m";
    }
    if (role == COLOR_ERROR) {
        return "\x1b[38;2;248;81;73m";
    }
    return "\x1b[38;2;230;237;243m";
}

static void shell_set_color_role(enum shell_color_role role) {
    active_color_role = role;
    if (!capture_active && !plain_output) {
        console_puts(color_role_seq(role));
    }
}

static void shell_reset_color_role(void) {
    shell_set_color_role(COLOR_DEFAULT);
}

void shell_emit_raw_putc(char c) {
    if (capture_active) {
        if (capture_length + 1U < sizeof(capture_buffer)) {
            capture_buffer[capture_length++] = c;
            capture_buffer[capture_length] = '\0';
        }
        return;
    }
    console_putc(c);
}

void shell_emit_raw_puts(const char *s) {
    if (s == 0) {
        return;
    }
    while (*s != '\0') {
        shell_emit_raw_putc(*s++);
    }
}

void shell_emit_raw_put_dec(unsigned long long val) {
    char tmp[32];
    size_t pos = 0;
    if (val == 0) {
        shell_emit_raw_putc('0');
        return;
    }
    while (val > 0 && pos < sizeof(tmp)) {
        tmp[pos++] = (char)('0' + (val % 10ULL));
        val /= 10ULL;
    }
    while (pos > 0) {
        shell_emit_raw_putc(tmp[--pos]);
    }
}

int shell_is_capturing(void) {
    return capture_active || plain_output;
}

static void shell_emit_putc(char c) {
    if (capture_active) {
        if (capture_length + 1U < sizeof(capture_buffer)) {
            capture_buffer[capture_length++] = c;
            capture_buffer[capture_length] = '\0';
        }
        return;
    }
    if (!plain_output) {
        console_puts(color_role_seq(active_color_role));
    }
    console_putc(c);
}

static void shell_emit_puts(const char *s) {
    if (s == 0) {
        return;
    }
    if (capture_active) {
        while (*s != '\0' && capture_length + 1U < sizeof(capture_buffer)) {
            capture_buffer[capture_length++] = *s++;
        }
        capture_buffer[capture_length] = '\0';
        return;
    }
    if (!plain_output) {
        console_puts(color_role_seq(active_color_role));
    }
    console_puts(s);
}

static void shell_emit_put_dec(uint64_t val) {
    if (!capture_active) {
        if (!plain_output) {
            console_puts(color_role_seq(active_color_role));
        }
        console_put_dec(val);
        return;
    }
    char tmp[32];
    size_t pos = 0;
    if (val == 0) {
        shell_emit_putc('0');
        return;
    }
    while (val > 0 && pos < sizeof(tmp)) {
        tmp[pos++] = (char)('0' + (val % 10U));
        val /= 10U;
    }
    while (pos > 0) {
        shell_emit_putc(tmp[--pos]);
    }
}

static void shell_emit_put_hex16(uint16_t val) {
    if (!capture_active) {
        if (!plain_output) {
            console_puts(color_role_seq(active_color_role));
        }
        console_put_hex16(val);
        return;
    }
    static const char hex_chars[] = "0123456789ABCDEF";
    shell_emit_putc(hex_chars[(val >> 12) & 0x0FU]);
    shell_emit_putc(hex_chars[(val >> 8) & 0x0FU]);
    shell_emit_putc(hex_chars[(val >> 4) & 0x0FU]);
    shell_emit_putc(hex_chars[val & 0x0FU]);
}

static void shell_emit_flag_puts(const char *s) {
    shell_set_color_role(COLOR_FLAG);
    shell_emit_puts(s);
    shell_set_color_role(COLOR_DATA);
}

static void shell_emit_flag_putc(char c) {
    shell_set_color_role(COLOR_FLAG);
    shell_emit_putc(c);
    shell_set_color_role(COLOR_DATA);
}

static void shell_emit_flag_dec(uint64_t val) {
    shell_set_color_role(COLOR_FLAG);
    shell_emit_put_dec(val);
    shell_set_color_role(COLOR_DATA);
}

static void shell_emit_put_hex64(uint64_t value) {
    static const char hex_digits[] = "0123456789abcdef";
    unsigned int shift = 60U;
    for (;;) {
        shell_emit_putc(hex_digits[(value >> shift) & 0xFULL]);
        if (shift == 0U) {
            break;
        }
        shift -= 4U;
    }
}

static void shell_emit_variant_identity(void) {
    shell_emit_flag_puts("arch: ");
    shell_set_color_role(COLOR_DATA);
    shell_emit_puts(variant_name());
    shell_emit_putc('\n');
    shell_emit_flag_puts("label: ");
    shell_emit_puts(variant_label());
    shell_emit_putc('\n');
    shell_emit_flag_puts("profile: ");
    shell_emit_puts(variant_profile());
    shell_emit_putc('\n');
    shell_emit_flag_puts("width: ");
    shell_emit_put_dec((uint64_t)variant_width_bits());
    shell_emit_putc('\n');
    shell_emit_flag_puts("word: ");
    shell_emit_put_dec((uint64_t)variant_word_bits());
    shell_emit_putc('\n');
    shell_emit_flag_puts("address: ");
    shell_emit_put_dec((uint64_t)variant_addr_bits());
    shell_emit_putc('\n');
    shell_emit_flag_puts("link: ");
    shell_emit_put_dec(variant_link_width());
    shell_emit_putc('\n');
    shell_emit_flag_puts("base: ");
    shell_emit_put_hex64(variant_kernel_base());
    shell_emit_putc('\n');
    shell_emit_flag_puts("extent: ");
    shell_emit_put_dec((uint64_t)variant_extent_ok(variant_kernel_base(), variant_extent_span()));
    shell_emit_putc('\n');
    shell_emit_raw_puts("self-ok: ");
    shell_emit_raw_puts(variant_self_check_ok() ? "yes" : "no");
    shell_emit_raw_putc('\n');
}

static int run_arch_command(void) {
    shell_emit_variant_identity();
    return 0;
}

static int run_width_command(void) {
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

static void bound64_put_dec(uint64_t value) {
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

static void bound64_put_hex64(uint64_t value) {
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

static int run_bound64_command(void) {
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

static int run_exc_command(void) {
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

static int parse_size_dec(const char *s, size_t *out_val);

static int run_sched_command(void) {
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

static int run_jobs_command(void) {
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

static int run_fg_command(const char *arg) {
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

static int run_bg_command(const char *arg) {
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

static int run_tasks_command(void) {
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

static int run_sleep_command(const char *arg) {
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

static int run_ring_command(void) {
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

static int run_usermode_command(void) {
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

static int run_blk_command(void) {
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

static int run_rfs_command(void) {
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

static int run_syscall_command(const char *arg) {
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

static int run_pf_command(void) {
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

static int str_equals(const char *a, const char *b) {
    while (*a != '\0' && *b != '\0') {
        if (*a != *b) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static int str_starts_with(const char *str, const char *prefix) {
    while (*prefix != '\0') {
        if (*str != *prefix) {
            return 0;
        }
        str++;
        prefix++;
    }
    return 1;
}

static char to_lower_ascii(char c) {
    if (c >= 'A' && c <= 'Z') {
        return (char)(c + ('a' - 'A'));
    }
    return c;
}

static int str_contains(const char *haystack, const char *needle) {
    if (*needle == '\0') {
        return 1;
    }
    for (size_t i = 0; haystack[i] != '\0'; i++) {
        size_t j = 0;
        while (needle[j] != '\0' && haystack[i + j] == needle[j]) {
            j++;
        }
        if (needle[j] == '\0') {
            return 1;
        }
    }
    return 0;
}

static int str_contains_icase(const char *haystack, const char *needle) {
    if (*needle == '\0') {
        return 1;
    }
    for (size_t i = 0; haystack[i] != '\0'; i++) {
        size_t j = 0;
        while (needle[j] != '\0' &&
               to_lower_ascii(haystack[i + j]) == to_lower_ascii(needle[j])) {
            j++;
        }
        if (needle[j] == '\0') {
            return 1;
        }
    }
    return 0;
}

static int str_greater_ascii(const char *a, const char *b) {
    size_t i = 0;
    while (a[i] != '\0' && b[i] != '\0') {
        if (a[i] != b[i]) {
            return (uint8_t)a[i] > (uint8_t)b[i];
        }
        i++;
    }
    return a[i] != '\0' && b[i] == '\0';
}

static size_t str_len(const char *s) {
    size_t n = 0;
    while (s[n] != '\0') {
        n++;
    }
    return n;
}

static void copy_str(char *dst, const char *src, size_t cap) {
    if (cap == 0) {
        return;
    }
    size_t i = 0;
    while (i + 1U < cap && src[i] != '\0') {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

static int parse_size_dec(const char *s, size_t *out_val) {
    if (s == 0 || *s == '\0' || out_val == 0) {
        return -1;
    }
    size_t val = 0;
    while (*s != '\0') {
        if (*s < '0' || *s > '9') {
            return -1;
        }
        val = (val * 10U) + (size_t)(*s - '0');
        s++;
    }
    *out_val = val;
    return 0;
}

static int wildcard_match(const char *pattern, const char *str) {
    const char *p = pattern;
    const char *s = str;
    const char *star_p = 0;
    const char *star_s = 0;

    while (*s != '\0') {
        if (*p == '?') {
            p++;
            s++;
        } else if (*p == '*') {
            star_p = p++;
            star_s = s;
        } else if (*p == *s) {
            p++;
            s++;
        } else if (star_p != 0) {
            p = star_p + 1;
            s = ++star_s;
        } else {
            return 0;
        }
    }

    while (*p == '*') {
        p++;
    }
    return *p == '\0';
}

static int has_wildcard(const char *s) {
    while (*s != '\0') {
        if (*s == '*' || *s == '?') {
            return 1;
        }
        s++;
    }
    return 0;
}

static int char_is_syntax(const char *s, size_t index) {
    int quote = 0;
    size_t i = 0;
    while (s[i] != '\0' && i <= index) {
        char c = s[i];
        if (c == '\\' && quote != '\'') {
            if (i + 1U == index) {
                return 0;
            }
            i += (s[i + 1U] != '\0') ? 2U : 1U;
            continue;
        }
        if (i == index) {
            return quote == 0;
        }
        if (quote == 0 && (c == '\'' || c == '"')) {
            quote = c;
        } else if (quote != 0 && c == (char)quote) {
            quote = 0;
        }
        i++;
    }
    return quote == 0;
}

static void unquote_text(const char *src, char *dst, size_t cap) {
    if (cap == 0) {
        return;
    }
    size_t len = 0;
    int quote = 0;
    size_t i = 0;
    while (src[i] != '\0') {
        if (quote == 0 && (src[i] == '\'' || src[i] == '"')) {
            quote = src[i++];
            continue;
        }
        if (quote != 0 && src[i] == (char)quote) {
            quote = 0;
            i++;
            continue;
        }
        if (src[i] == '\\' && quote != '\'' && src[i + 1U] != '\0') {
            i++;
        }
        if (len + 1U < cap) {
            dst[len++] = src[i];
        }
        i++;
    }
    dst[len] = '\0';
}

static int token_has_quoting(const char *tok) {
    for (size_t i = 0; tok[i] != '\0'; i++) {
        if (tok[i] == '\'' || tok[i] == '"' || tok[i] == '\\') {
            return 1;
        }
    }
    return 0;
}

static void expand_globs_in_line(const char *src, char *dst, size_t dst_cap) {
    if (dst_cap == 0) {
        return;
    }
    if (!vfs_is_mounted() || !has_wildcard(src)) {
        copy_str(dst, src, dst_cap);
        return;
    }

    size_t out_pos = 0;
    size_t i = 0;
    while (src[i] != '\0' && out_pos + 1U < dst_cap) {
        if (src[i] == ' ') {
            dst[out_pos++] = src[i++];
            continue;
        }

        char tok[SHELL_LINE_MAX];
        size_t tlen = 0;
        int quote = 0;
        while (src[i] != '\0') {
            if (quote == 0 && src[i] == ' ') {
                break;
            }
            if (quote == 0 && (src[i] == '\'' || src[i] == '"')) {
                quote = src[i];
            } else if (quote != 0 && src[i] == (char)quote) {
                quote = 0;
            }
            if (src[i] == '\\' && quote != '\'' && src[i + 1U] != '\0') {
                if (tlen + 1U < sizeof(tok)) {
                    tok[tlen++] = src[i];
                }
                i++;
            }
            if (tlen + 1U < sizeof(tok)) {
                tok[tlen++] = src[i];
            }
            i++;
        }
        tok[tlen] = '\0';

        if (!has_wildcard(tok) || token_has_quoting(tok)) {
            for (size_t k = 0; tok[k] != '\0' && out_pos + 1U < dst_cap; k++) {
                dst[out_pos++] = tok[k];
            }
            continue;
        }

        size_t entry_total = vfs_entry_count();
        size_t expanded_matches = 0;
        for (size_t e = 0; e < entry_total; e++) {
            struct vfs_file_info info;
            if (vfs_get_entry(e, &info) != 0) {
                continue;
            }
            if (wildcard_match(tok, info.name)) {
                if (expanded_matches > 0 && out_pos + 1U < dst_cap) {
                    dst[out_pos++] = ' ';
                }
                for (size_t k = 0; info.name[k] != '\0' && out_pos + 1U < dst_cap; k++) {
                    dst[out_pos++] = info.name[k];
                }
                expanded_matches++;
            }
        }

        if (expanded_matches == 0) {
            for (size_t k = 0; tok[k] != '\0' && out_pos + 1U < dst_cap; k++) {
                dst[out_pos++] = tok[k];
            }
        }
    }
    dst[out_pos] = '\0';
}

static int is_var_char(char c) {
    return (c >= 'A' && c <= 'Z') ||
           (c >= 'a' && c <= 'z') ||
           (c >= '0' && c <= '9') ||
           c == '_';
}

static int is_alias_char(char c) {
    return is_var_char(c) || c == '-';
}

int shell_set_var(const char *name, const char *value) {
    if (name == 0 || *name == '\0' || value == 0) {
        return -1;
    }
    for (size_t i = 0; name[i] != '\0'; i++) {
        if (!is_var_char(name[i]) || (i == 0 && name[i] >= '0' && name[i] <= '9')) {
            return -1;
        }
    }

    size_t free_idx = SHELL_ENV_MAX;
    for (size_t i = 0; i < SHELL_ENV_MAX; i++) {
        if (env_table[i].active && str_equals(env_table[i].name, name)) {
            copy_str(env_table[i].value, value, sizeof(env_table[i].value));
            return 0;
        }
        if (!env_table[i].active && free_idx == SHELL_ENV_MAX) {
            free_idx = i;
        }
    }

    if (free_idx == SHELL_ENV_MAX) {
        return -1;
    }

    copy_str(env_table[free_idx].name, name, sizeof(env_table[free_idx].name));
    copy_str(env_table[free_idx].value, value, sizeof(env_table[free_idx].value));
    env_table[free_idx].active = 1;
    return 0;
}

const char *shell_get_var(const char *name) {
    if (name == 0 || *name == '\0') {
        return 0;
    }
    for (size_t i = 0; i < SHELL_ENV_MAX; i++) {
        if (env_table[i].active && str_equals(env_table[i].name, name)) {
            return env_table[i].value;
        }
    }
    return 0;
}

int shell_set_alias(const char *name, const char *expansion) {
    if (name == 0 || *name == '\0' || expansion == 0 || *expansion == '\0') {
        return -1;
    }
    for (size_t i = 0; name[i] != '\0'; i++) {
        if (!is_alias_char(name[i])) {
            return -1;
        }
    }

    size_t free_idx = SHELL_ALIAS_MAX;
    for (size_t i = 0; i < SHELL_ALIAS_MAX; i++) {
        if (alias_table[i].active && str_equals(alias_table[i].name, name)) {
            copy_str(alias_table[i].expansion, expansion, sizeof(alias_table[i].expansion));
            return 0;
        }
        if (!alias_table[i].active && free_idx == SHELL_ALIAS_MAX) {
            free_idx = i;
        }
    }

    if (free_idx == SHELL_ALIAS_MAX) {
        return -1;
    }

    copy_str(alias_table[free_idx].name, name, sizeof(alias_table[free_idx].name));
    copy_str(alias_table[free_idx].expansion, expansion, sizeof(alias_table[free_idx].expansion));
    alias_table[free_idx].active = 1;
    return 0;
}

static int shell_unset_alias(const char *name) {
    if (name == 0 || *name == '\0') {
        return -1;
    }
    for (size_t i = 0; i < SHELL_ALIAS_MAX; i++) {
        if (alias_table[i].active && str_equals(alias_table[i].name, name)) {
            alias_table[i].active = 0;
            alias_table[i].name[0] = '\0';
            alias_table[i].expansion[0] = '\0';
            return 0;
        }
    }
    return -1;
}

const char *shell_get_alias(const char *name) {
    if (name == 0 || *name == '\0') {
        return 0;
    }
    for (size_t i = 0; i < SHELL_ALIAS_MAX; i++) {
        if (alias_table[i].active && str_equals(alias_table[i].name, name)) {
            return alias_table[i].expansion;
        }
    }
    return 0;
}

static int persist_aliases_to_vfs(void) {
    if (!vfs_is_mounted()) {
        return -1;
    }
    char out_buf[SHELL_CAT_BUF_MAX];
    size_t pos = 0;
    for (size_t i = 0; i < SHELL_ALIAS_MAX && pos + 8U < sizeof(out_buf); i++) {
        if (!alias_table[i].active) {
            continue;
        }
        const char *prefix = "alias ";
        for (size_t k = 0; prefix[k] != '\0' && pos + 1U < sizeof(out_buf); k++) {
            out_buf[pos++] = prefix[k];
        }
        for (size_t k = 0; alias_table[i].name[k] != '\0' && pos + 1U < sizeof(out_buf); k++) {
            out_buf[pos++] = alias_table[i].name[k];
        }
        if (pos + 1U < sizeof(out_buf)) {
            out_buf[pos++] = '=';
        }
        for (size_t k = 0; alias_table[i].expansion[k] != '\0' && pos + 1U < sizeof(out_buf); k++) {
            out_buf[pos++] = alias_table[i].expansion[k];
        }
        if (pos + 1U < sizeof(out_buf)) {
            out_buf[pos++] = '\n';
        }
    }
    out_buf[pos] = '\0';
    auth_begin_bypass();
    int rc = vfs_write_file(SHELL_ALIASES_FILE, out_buf, pos);
    auth_end_bypass();
    return rc;
}

static void expand_vars(const char *src, char *dst, size_t dst_cap) {
    if (dst_cap == 0) {
        return;
    }
    size_t out_pos = 0;
    size_t i = 0;
    int quote = 0;
    while (src[i] != '\0' && out_pos + 1U < dst_cap) {
        char c = src[i];
        if (quote == 0 && (c == '\'' || c == '"')) {
            quote = c;
            dst[out_pos++] = src[i++];
            continue;
        }
        if (quote != 0 && c == (char)quote) {
            quote = 0;
            dst[out_pos++] = src[i++];
            continue;
        }
        if (c == '\\' && quote != '\'' && src[i + 1U] != '\0') {
            dst[out_pos++] = src[i++];
            if (out_pos + 1U < dst_cap) {
                dst[out_pos++] = src[i++];
            }
            continue;
        }
        if (quote != '\'' && src[i] == '$' && is_var_char(src[i + 1U])) {
            char var_name[SHELL_ENV_NAME_MAX];
            size_t vlen = 0;
            i++;
            while (is_var_char(src[i])) {
                if (vlen + 1U < sizeof(var_name)) {
                    var_name[vlen++] = src[i];
                }
                i++;
            }
            var_name[vlen] = '\0';

            const char *val = shell_get_var(var_name);
            if (val != 0) {
                for (size_t j = 0; val[j] != '\0' && out_pos + 1U < dst_cap; j++) {
                    dst[out_pos++] = val[j];
                }
            }
        } else {
            dst[out_pos++] = src[i++];
        }
    }
    dst[out_pos] = '\0';
}

static void record_history(const char *cmd) {
    if (cmd == 0 || *cmd == '\0' || str_starts_with(cmd, "history")) {
        return;
    }
    if (history_count > 0 && str_equals(history_entries[history_count - 1U], cmd)) {
        return;
    }
    if (history_count < SHELL_HISTORY_MAX) {
        copy_str(history_entries[history_count++], cmd, SHELL_LINE_MAX);
        return;
    }
    for (size_t i = 0; i + 1U < SHELL_HISTORY_MAX; i++) {
        copy_str(history_entries[i], history_entries[i + 1U], SHELL_LINE_MAX);
    }
    copy_str(history_entries[SHELL_HISTORY_MAX - 1U], cmd, SHELL_LINE_MAX);
}

static const char *next_token(const char *p, char *out_tok, size_t out_cap) {
    while (*p == ' ') {
        p++;
    }
    size_t len = 0;
    int quote = 0;
    while (*p != '\0') {
        if (quote == 0 && *p == ' ') {
            break;
        }
        if (quote == 0 && (*p == '\'' || *p == '"')) {
            quote = *p;
            p++;
            continue;
        }
        if (quote != 0 && *p == (char)quote) {
            quote = 0;
            p++;
            continue;
        }
        if (*p == '\\' && quote != '\'' && p[1] != '\0') {
            p++;
        }
        if (len + 1U < out_cap) {
            out_tok[len++] = *p;
        }
        p++;
    }
    out_tok[len] = '\0';
    while (*p == ' ') {
        p++;
    }
    return p;
}

static int strip_job_background(char *stage) {
    size_t n;
    if (!stage) {
        return 0;
    }
    n = str_len(stage);
    while (n > 0 && stage[n - 1U] == ' ') {
        n = n - 1U;
        stage[n] = '\0';
    }
    if (n > 0 && stage[n - 1U] == '&' && (n < 2U || stage[n - 2U] != '&')) {
        n = n - 1U;
        stage[n] = '\0';
        while (n > 0 && stage[n - 1U] == ' ') {
            n = n - 1U;
            stage[n] = '\0';
        }
        return 1;
    }
    return 0;
}

static const char *next_chain_stage(const char *cursor, char *out_stage, size_t cap, enum chain_op *out_op) {
    while (*cursor == ' ') {
        cursor++;
    }
    if (*cursor == '\0') {
        out_stage[0] = '\0';
        *out_op = CHAIN_END;
        return cursor;
    }

    size_t pos = 0;
    enum chain_op op = CHAIN_END;
    const char *stage_start = cursor;

    while (*cursor != '\0') {
        size_t index = (size_t)(cursor - stage_start);
        if (*cursor == ';' && char_is_syntax(stage_start, index)) {
            op = CHAIN_SEQ;
            cursor++;
            break;
        }
        if (cursor[0] == '&' && cursor[1] == '&' && char_is_syntax(stage_start, index)) {
            op = CHAIN_AND;
            cursor += 2;
            break;
        }
        if (pos + 1U < cap) {
            out_stage[pos++] = *cursor;
        }
        cursor++;
    }

    while (pos > 0 && out_stage[pos - 1U] == ' ') {
        pos--;
    }
    out_stage[pos] = '\0';
    *out_op = op;
    return cursor;
}

static void split_redirection(const char *stage, char *out_cmd, size_t cmd_cap, enum redirect_mode *out_mode, char *out_file, size_t file_cap) {
    *out_mode = REDIRECT_NONE;
    out_file[0] = '\0';
    size_t len = str_len(stage);
    size_t redir_pos = len;
    enum redirect_mode mode = REDIRECT_NONE;

    for (size_t i = 0; i < len; i++) {
        if (stage[i] == '>' && char_is_syntax(stage, i)) {
            if (i + 1U < len && stage[i + 1U] == '>') {
                mode = REDIRECT_APPEND;
            } else {
                mode = REDIRECT_WRITE;
            }
            redir_pos = i;
            break;
        }
    }

    size_t cend = redir_pos;
    while (cend > 0 && stage[cend - 1U] == ' ') {
        cend--;
    }
    size_t ccopy = (cend + 1U < cmd_cap) ? cend : (cmd_cap - 1U);
    for (size_t i = 0; i < ccopy; i++) {
        out_cmd[i] = stage[i];
    }
    out_cmd[ccopy] = '\0';

    if (mode == REDIRECT_NONE) {
        return;
    }

    const char *fp = stage + redir_pos + ((mode == REDIRECT_APPEND) ? 2U : 1U);
    (void)next_token(fp, out_file, file_cap);
    if (out_file[0] != '\0') {
        *out_mode = mode;
    }
}

static void print_prompt(void) {
    const char *user;
    const char *cwd;
    if (store_is_session_active()) {
        shell_set_color_role(COLOR_COMMAND);
        console_puts("store> ");
        shell_reset_color_role();
        return;
    }
    user = auth_current_user();
    if (user == 0 || user[0] == '\0') {
        user = "root";
    }
    cwd = vfs_is_mounted() ? vfs_getcwd() : "/";
    if (cwd == 0 || cwd[0] == '\0') {
        cwd = "/";
    }
    shell_set_color_role(COLOR_COMMAND);
    console_puts(user);
    console_puts("@kernel:");
    shell_set_color_role(COLOR_DATA);
    console_puts(cwd);
    shell_set_color_role(COLOR_FLAG);
    console_puts(auth_current_uid() == 0 ? "  #  " : "  $  ");
    shell_reset_color_role();
}

static void redraw_input_line(unsigned int prev_len, unsigned int prev_cursor) {
    while (prev_cursor > 0U) {
        console_putc('\b');
        prev_cursor--;
    }
    {
        int in_cmd = 1;
        int in_quote = 0;
        for (unsigned int i = 0; i < line_length; i++) {
            char ch = line_buffer[i];
            if (in_quote) {
                shell_set_color_role(COLOR_DATA);
                if (ch == '"' || ch == '\'') {
                    in_quote = 0;
                }
            } else if (ch == '"' || ch == '\'') {
                in_quote = 1;
                shell_set_color_role(COLOR_DATA);
            } else if (ch == ' ') {
                in_cmd = 0;
                shell_set_color_role(COLOR_DEFAULT);
            } else if (!in_cmd && ch == '-') {
                shell_set_color_role(COLOR_FLAG);
            } else if (in_cmd) {
                shell_set_color_role(COLOR_COMMAND);
            } else {
                shell_set_color_role(COLOR_DATA);
            }
            console_putc(ch);
        }
        shell_reset_color_role();
    }
    for (unsigned int i = line_length; i < prev_len; i++) {
        console_putc(' ');
    }
    for (unsigned int i = line_length; i < prev_len; i++) {
        console_putc('\b');
    }
    unsigned int tail = line_length;
    while (tail > cursor_pos) {
        console_putc('\b');
        tail--;
    }
}

static void load_history_into_line(int idx) {
    unsigned int prev_len = line_length;
    unsigned int prev_cursor = cursor_pos;
    if (idx < 0 || (size_t)idx >= history_count) {
        line_buffer[0] = '\0';
        line_length = 0;
        cursor_pos = 0;
        history_nav_index = -1;
    } else {
        copy_str(line_buffer, history_entries[(size_t)idx], sizeof(line_buffer));
        line_length = (unsigned int)str_len(line_buffer);
        cursor_pos = line_length;
        history_nav_index = idx;
    }
    redraw_input_line(prev_len, prev_cursor);
}

static void handle_tab_completion(void) {
    unsigned int seg_start = 0;
    for (unsigned int i = 0; i < cursor_pos; i++) {
        if (line_buffer[i] == ';' ||
            line_buffer[i] == '|' ||
            (line_buffer[i] == '&' && i + 1U < cursor_pos && line_buffer[i + 1U] == '&')) {
            seg_start = i + ((line_buffer[i] == '&') ? 2U : 1U);
        }
    }
    while (seg_start < cursor_pos && line_buffer[seg_start] == ' ') {
        seg_start++;
    }

    unsigned int tok_start = seg_start;
    for (unsigned int i = seg_start; i < cursor_pos; i++) {
        if (line_buffer[i] == ' ' || line_buffer[i] == '>') {
            tok_start = i + 1U;
        }
    }

    int completing_command = 1;
    for (unsigned int i = seg_start; i < tok_start; i++) {
        if (line_buffer[i] == ' ') {
            completing_command = 0;
            break;
        }
    }

    char prefix[SHELL_LINE_MAX];
    unsigned int plen = cursor_pos - tok_start;
    if (plen >= sizeof(prefix)) {
        plen = (unsigned int)(sizeof(prefix) - 1U);
    }
    for (unsigned int i = 0; i < plen; i++) {
        prefix[i] = line_buffer[tok_start + i];
    }
    prefix[plen] = '\0';

    const char *match = 0;
    size_t match_count = 0;
    int match_is_dir = 0;

    if (completing_command) {
        for (size_t i = 0; i < SHELL_COMMAND_COUNT; i++) {
            if (str_starts_with(shell_command_names[i], prefix)) {
                match = shell_command_names[i];
                match_count++;
            }
        }
        for (size_t i = 0; i < SHELL_ALIAS_MAX; i++) {
            if (alias_table[i].active && str_starts_with(alias_table[i].name, prefix)) {
                match = alias_table[i].name;
                match_count++;
            }
        }
    } else if (vfs_is_mounted()) {
        static char candidate_names[VFS_MAX_ENTRIES][VFS_NAME_MAX];
        size_t count = vfs_entry_count();
        for (size_t i = 0; i < count && i < VFS_MAX_ENTRIES; i++) {
            struct vfs_file_info info;
            if (vfs_get_entry(i, &info) != 0) {
                continue;
            }
            if (str_starts_with(info.name, prefix)) {
                copy_str(candidate_names[match_count], info.name, sizeof(candidate_names[match_count]));
                match = candidate_names[match_count];
                match_is_dir = (info.type == VFS_TYPE_DIR) ? 1 : 0;
                match_count++;
            }
        }
    }

    if (match_count == 1U && match != 0) {
        size_t mlen = str_len(match);
        unsigned int prev_len = line_length;
        unsigned int prev_cursor = cursor_pos;

        char suffix_tail[SHELL_LINE_MAX];
        unsigned int tail_len = line_length - cursor_pos;
        for (unsigned int i = 0; i < tail_len; i++) {
            suffix_tail[i] = line_buffer[cursor_pos + i];
        }

        unsigned int pos = tok_start;
        for (size_t i = 0; i < mlen && pos + 1U < SHELL_LINE_MAX; i++) {
            line_buffer[pos++] = match[i];
        }
        if (completing_command && pos + 1U < SHELL_LINE_MAX) {
            line_buffer[pos++] = ' ';
        } else if (!completing_command && match_is_dir && pos + 1U < SHELL_LINE_MAX) {
            line_buffer[pos++] = '/';
        }

        unsigned int new_cursor = pos;
        for (unsigned int i = 0; i < tail_len && pos + 1U < SHELL_LINE_MAX; i++) {
            line_buffer[pos++] = suffix_tail[i];
        }
        line_buffer[pos] = '\0';
        line_length = pos;
        cursor_pos = new_cursor;
        redraw_input_line(prev_len, prev_cursor);
    }
}

static void print_hex_byte(uint8_t byte) {
    static const char hex_chars[] = "0123456789ABCDEF";
    shell_emit_putc(hex_chars[(byte >> 4) & 0x0FU]);
    shell_emit_putc(hex_chars[byte & 0x0FU]);
}

static int print_pci_devices(void) {
    size_t count = pci_get_device_count();
    shell_emit_flag_puts("PCI devices: ");
    shell_emit_put_dec(count);
    shell_emit_puts("\n");
    for (size_t i = 0; i < count; i++) {
        const struct pci_device *dev = pci_get_device(i);
        if (dev == 0) {
            continue;
        }
        shell_emit_put_dec(dev->bus);
        shell_emit_flag_puts(":");
        shell_emit_put_dec(dev->slot);
        shell_emit_flag_puts(".");
        shell_emit_put_dec(dev->func);
        shell_emit_puts(" ");
        shell_emit_put_hex16(dev->vendor_id);
        shell_emit_flag_puts(":");
        shell_emit_put_hex16(dev->device_id);
        shell_emit_flag_puts(" class=");
        shell_emit_put_dec(dev->class_code);
        shell_emit_flag_puts("/");
        shell_emit_put_dec(dev->subclass_code);
        shell_emit_puts("\n");
    }
    return 0;
}

static int print_disks(void) {
    size_t ahci_ports = ahci_get_port_count();
    size_t block_count = block_get_count();
    shell_emit_flag_puts("AHCI active ports: ");
    shell_emit_put_dec(ahci_ports);
    shell_emit_flag_puts(" Block devices: ");
    shell_emit_put_dec(block_count);
    shell_emit_puts("\n");

    for (size_t i = 0; i < block_count; i++) {
        const struct block_device *dev = block_get_device(i);
        if (dev == 0) {
            continue;
        }
        shell_emit_puts("  ");
        shell_emit_puts(dev->name);
        shell_emit_flag_puts(" sector_size=");
        shell_emit_put_dec(dev->sector_size);
        shell_emit_puts("\n");
    }
    return 0;
}

static int run_readtest(void) {
    if (block_get_count() == 0) {
        shell_emit_puts("No block device available.\n");
        return -1;
    }

    uint8_t sector[BLOCK_SECTOR_SIZE];
    for (size_t i = 0; i < BLOCK_SECTOR_SIZE; i++) {
        sector[i] = 0;
    }

    if (block_read_sectors(0, 0, 1, sector) != 0) {
        shell_emit_puts("Sector 0 read failed.\n");
        return -1;
    }

    const struct block_device *dev = block_get_device(0);
    shell_emit_puts(dev->name);
    shell_emit_flag_puts(" sector 0:");
    for (size_t i = 0; i < 16U; i++) {
        shell_emit_putc(' ');
        print_hex_byte(sector[i]);
    }
    shell_emit_puts("\n");
    return 0;
}

static int matches_filter(const struct vfs_file_info *info, enum entry_filter_mode mode) {
    if (mode == FILTER_FILE) {
        return info->type == VFS_TYPE_FILE;
    }
    if (mode == FILTER_DIR) {
        return info->type == VFS_TYPE_DIR;
    }
    return 1;
}

static int should_swap_entries(const struct vfs_file_info *a, const struct vfs_file_info *b, enum entry_sort_mode sort) {
    if (sort == SORT_SIZE) {
        return a->size > b->size;
    }
    if (sort == SORT_NAME) {
        size_t i = 0;
        while (a->name[i] != '\0' && b->name[i] != '\0') {
            if (a->name[i] != b->name[i]) {
                return (uint8_t)a->name[i] > (uint8_t)b->name[i];
            }
            i++;
        }
        return a->name[i] != '\0' && b->name[i] == '\0';
    }
    return 0;
}

static int parse_list_options(const char *arg, struct list_options *opts) {
    opts->filter = FILTER_ALL;
    opts->sort = SORT_NONE;
    opts->prefix[0] = '\0';

    char tok[64];
    const char *cur = arg;
    while (*cur != '\0') {
        cur = next_token(cur, tok, sizeof(tok));
        if (tok[0] == '\0') {
            break;
        }
        if (str_starts_with(tok, "--type=")) {
            const char *val = tok + 7;
            if (str_equals(val, "file")) {
                opts->filter = FILTER_FILE;
            } else if (str_equals(val, "dir")) {
                opts->filter = FILTER_DIR;
            } else if (str_equals(val, "all")) {
                opts->filter = FILTER_ALL;
            } else {
                return -1;
            }
        } else if (str_starts_with(tok, "--sort=")) {
            const char *val = tok + 7;
            if (str_equals(val, "name")) {
                opts->sort = SORT_NAME;
            } else if (str_equals(val, "size")) {
                opts->sort = SORT_SIZE;
            } else if (str_equals(val, "none")) {
                opts->sort = SORT_NONE;
            } else {
                return -1;
            }
        } else if (str_starts_with(tok, "--prefix=")) {
            copy_str(opts->prefix, tok + 9, sizeof(opts->prefix));
        } else {
            return -1;
        }
    }
    return 0;
}

static int run_ls(const char *arg) {
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }

    struct list_options opts;
    if (parse_list_options(arg, &opts) != 0) {
        shell_emit_puts("Usage: ls [--type=file|dir|all] [--sort=name|size] [--prefix=<str>]\n");
        return -1;
    }

    size_t raw_count = vfs_entry_count();
    struct vfs_file_info items[VFS_MAX_ENTRIES];
    size_t kept = 0;

    for (size_t i = 0; i < raw_count && kept < VFS_MAX_ENTRIES; i++) {
        struct vfs_file_info info;
        if (vfs_get_entry(i, &info) != 0) {
            continue;
        }
        if (!matches_filter(&info, opts.filter)) {
            continue;
        }
        if (opts.prefix[0] != '\0' && !str_starts_with(info.name, opts.prefix)) {
            continue;
        }
        items[kept++] = info;
    }

    if (opts.sort != SORT_NONE) {
        for (size_t i = 0; i < kept; i++) {
            for (size_t j = i + 1U; j < kept; j++) {
                if (should_swap_entries(&items[i], &items[j], opts.sort)) {
                    struct vfs_file_info tmp = items[i];
                    items[i] = items[j];
                    items[j] = tmp;
                }
            }
        }
    }

    shell_emit_flag_puts("Entries: ");
    shell_emit_put_dec(kept);
    shell_emit_puts("\n");

    for (size_t i = 0; i < kept; i++) {
        if (items[i].type == VFS_TYPE_DIR) {
            shell_emit_puts("  ");
            shell_emit_puts(items[i].name);
            shell_emit_flag_puts("/\n");
        } else {
            shell_emit_puts("  ");
            shell_emit_puts(items[i].name);
            shell_emit_puts(" ");
            shell_emit_put_dec(items[i].size);
            shell_emit_flag_puts("B");
            if ((items[i].flags & VFS_FLAG_COMPRESSED) != 0) {
                shell_emit_flag_puts(" [RLE]");
            }
            shell_emit_puts("\n");
        }
    }
    return 0;
}

static int run_find(const char *arg) {
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }

    struct find_options opts;
    opts.filter = FILTER_ALL;
    opts.sort = SORT_NONE;
    opts.prefix[0] = '\0';
    opts.name_substr[0] = '\0';

    char tok[64];
    const char *cur = arg;
    while (*cur != '\0') {
        cur = next_token(cur, tok, sizeof(tok));
        if (tok[0] == '\0') {
            break;
        }
        if (str_starts_with(tok, "--type=")) {
            const char *val = tok + 7;
            if (str_equals(val, "file")) {
                opts.filter = FILTER_FILE;
            } else if (str_equals(val, "dir")) {
                opts.filter = FILTER_DIR;
            } else if (str_equals(val, "all")) {
                opts.filter = FILTER_ALL;
            } else {
                shell_emit_puts("Usage: find [--name=<str>] [--type=file|dir|all] [--sort=name|size|none] [--prefix=<str>]\n");
                return -1;
            }
        } else if (str_starts_with(tok, "--sort=")) {
            const char *val = tok + 7;
            if (str_equals(val, "name")) {
                opts.sort = SORT_NAME;
            } else if (str_equals(val, "size")) {
                opts.sort = SORT_SIZE;
            } else if (str_equals(val, "none")) {
                opts.sort = SORT_NONE;
            } else {
                shell_emit_puts("Usage: find [--name=<str>] [--type=file|dir|all] [--sort=name|size|none] [--prefix=<str>]\n");
                return -1;
            }
        } else if (str_starts_with(tok, "--prefix=")) {
            copy_str(opts.prefix, tok + 9, sizeof(opts.prefix));
        } else if (str_starts_with(tok, "--name=")) {
            copy_str(opts.name_substr, tok + 7, sizeof(opts.name_substr));
        } else {
            shell_emit_puts("Usage: find [--name=<str>] [--type=file|dir|all] [--sort=name|size|none] [--prefix=<str>]\n");
            return -1;
        }
    }

    size_t count = vfs_entry_count();
    struct vfs_file_info items[VFS_MAX_ENTRIES];
    size_t matches = 0;
    for (size_t i = 0; i < count && matches < VFS_MAX_ENTRIES; i++) {
        struct vfs_file_info info;
        if (vfs_get_entry(i, &info) != 0) {
            continue;
        }
        if (!matches_filter(&info, opts.filter)) {
            continue;
        }
        if (opts.prefix[0] != '\0' && !str_starts_with(info.name, opts.prefix)) {
            continue;
        }
        if (opts.name_substr[0] != '\0' && !str_contains(info.name, opts.name_substr)) {
            continue;
        }
        items[matches++] = info;
    }

    if (opts.sort != SORT_NONE) {
        for (size_t i = 0; i < matches; i++) {
            for (size_t j = i + 1U; j < matches; j++) {
                if (should_swap_entries(&items[i], &items[j], opts.sort)) {
                    struct vfs_file_info tmp = items[i];
                    items[i] = items[j];
                    items[j] = tmp;
                }
            }
        }
    }

    for (size_t i = 0; i < matches; i++) {
        shell_emit_puts("  ");
        shell_emit_puts(vfs_getcwd());
        if (!str_equals(vfs_getcwd(), "/")) {
            shell_emit_puts("/");
        }
        shell_emit_puts(items[i].name);
        if (items[i].type == VFS_TYPE_DIR) {
            shell_emit_flag_puts("/\n");
        } else {
            shell_emit_flag_puts(" (");
            shell_emit_put_dec(items[i].size);
            shell_emit_flag_puts("B)\n");
        }
    }

    shell_emit_flag_puts("Matches: ");
    shell_emit_put_dec(matches);
    shell_emit_puts("\n");
    return 0;
}

static int run_repeat(const char *arg) {
    char tok[64];
    size_t count = 0;
    const char *cur = arg;

    while (*cur == ' ') {
        cur++;
    }
    if (!str_starts_with(cur, "--count=")) {
        shell_emit_puts("Usage: repeat --count=<n> <command>\n");
        return -1;
    }

    cur = next_token(cur, tok, sizeof(tok));
    if (parse_size_dec(tok + 8, &count) != 0 || count == 0 || count > 32U) {
        shell_emit_puts("Usage: repeat --count=<1..32> <command>\n");
        return -1;
    }

    while (*cur == ' ') {
        cur++;
    }
    if (*cur == '\0') {
        shell_emit_puts("Usage: repeat --count=<1..32> <command>\n");
        return -1;
    }

    int last_status = 0;
    for (size_t i = 0; i < count; i++) {
        last_status = shell_execute_line(cur);
    }
    return last_status;
}

static int run_history(const char *arg) {
    char tok[32];
    const char *rest = next_token(arg, tok, sizeof(tok));
    if (tok[0] == '\0') {
        for (size_t i = 0; i < history_count; i++) {
            shell_emit_flag_dec(i + 1U);
            shell_emit_flag_puts(": ");
            shell_emit_puts(history_entries[i]);
            shell_emit_puts("\n");
        }
        return 0;
    }

    if (str_equals(tok, "run")) {
        char idx_tok[32];
        (void)next_token(rest, idx_tok, sizeof(idx_tok));
        size_t idx = 0;
        if (parse_size_dec(idx_tok, &idx) != 0 || idx == 0 || idx > history_count) {
            shell_emit_puts("Usage: history run <1..N>\n");
            return -1;
        }
        return shell_execute_line(history_entries[idx - 1U]);
    }

    shell_emit_puts("Usage: history [run <index>]\n");
    return -1;
}

static int run_set(const char *arg) {
    char name[SHELL_ENV_NAME_MAX];
    const char *val = next_token(arg, name, sizeof(name));
    char value_buf[SHELL_ENV_VAL_MAX];
    unquote_text(val, value_buf, sizeof(value_buf));
    if (name[0] == '\0' || value_buf[0] == '\0') {
        shell_emit_puts("Usage: set <NAME> <VALUE>\n");
        return -1;
    }
    if (shell_set_var(name, value_buf) != 0) {
        shell_emit_puts("Set failed: ");
        shell_emit_puts(name);
        shell_emit_puts("\n");
        return -1;
    }
    shell_emit_puts(name);
    shell_emit_flag_puts("=");
    shell_emit_puts(value_buf);
    shell_emit_puts("\n");
    return 0;
}

static int run_env(void) {
    for (size_t i = 0; i < SHELL_ENV_MAX; i++) {
        if (env_table[i].active) {
            shell_emit_puts("  ");
            shell_emit_puts(env_table[i].name);
            shell_emit_flag_puts("=");
            shell_emit_puts(env_table[i].value);
            shell_emit_puts("\n");
        }
    }
    return 0;
}

static int run_alias(const char *arg) {
    while (*arg == ' ') {
        arg++;
    }
    if (*arg == '\0') {
        for (size_t i = 0; i < SHELL_ALIAS_MAX; i++) {
            if (alias_table[i].active) {
                shell_emit_puts("  ");
                shell_emit_puts(alias_table[i].name);
                shell_emit_flag_puts("=");
                shell_emit_puts(alias_table[i].expansion);
                shell_emit_puts("\n");
            }
        }
        return 0;
    }

    char name[SHELL_ALIAS_NAME_MAX];
    size_t nlen = 0;
    const char *p = arg;
    while (*p != '\0' && *p != '=' && *p != ' ') {
        if (nlen + 1U < sizeof(name)) {
            name[nlen++] = *p;
        }
        p++;
    }
    name[nlen] = '\0';

    const char *expansion = 0;
    if (*p == '=') {
        expansion = p + 1;
    } else {
        while (*p == ' ') {
            p++;
        }
        expansion = p;
    }

    if (name[0] == '\0' || expansion == 0 || *expansion == '\0') {
        shell_emit_puts("Usage: alias <name>=<command> or alias <name> <command>\n");
        return -1;
    }

    char expansion_buf[SHELL_ALIAS_VAL_MAX];
    unquote_text(expansion, expansion_buf, sizeof(expansion_buf));
    if (expansion_buf[0] == '\0') {
        shell_emit_puts("Usage: alias <name>=<command> or alias <name> <command>\n");
        return -1;
    }

    if (shell_set_alias(name, expansion_buf) != 0) {
        shell_emit_puts("Alias failed: ");
        shell_emit_puts(name);
        shell_emit_puts("\n");
        return -1;
    }

    (void)persist_aliases_to_vfs();
    shell_emit_flag_puts("alias ");
    shell_emit_puts(name);
    shell_emit_flag_puts("=");
    shell_emit_puts(expansion_buf);
    shell_emit_puts("\n");
    return 0;
}

static int run_unalias(const char *arg) {
    char name[SHELL_ALIAS_NAME_MAX];
    (void)next_token(arg, name, sizeof(name));
    if (name[0] == '\0') {
        shell_emit_puts("Usage: unalias <name>\n");
        return -1;
    }
    if (shell_unset_alias(name) != 0) {
        shell_emit_puts("Alias not found: ");
        shell_emit_puts(name);
        shell_emit_puts("\n");
        return -1;
    }
    (void)persist_aliases_to_vfs();
    shell_emit_puts("Removed alias ");
    shell_emit_puts(name);
    shell_emit_puts("\n");
    return 0;
}

int shell_source_script(const char *path) {
    if (path == 0 || *path == '\0') {
        return -1;
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }
    if (script_depth >= SHELL_SCRIPT_DEPTH_MAX) {
        shell_emit_puts("Script nesting limit reached.\n");
        return -1;
    }

    char buf[SHELL_CAT_BUF_MAX];
    size_t read_bytes = 0;
    if (vfs_read_file(path, buf, SHELL_CAT_BUF_MAX - 1U, &read_bytes) != 0) {
        shell_emit_puts("Script not found: ");
        shell_emit_puts(path);
        shell_emit_puts("\n");
        return -1;
    }
    buf[read_bytes] = '\0';

    script_depth++;
    int last_status = 0;
    size_t i = 0;
    while (i < read_bytes) {
        char line[SHELL_LINE_MAX];
        size_t llen = 0;
        while (i < read_bytes && buf[i] != '\n' && buf[i] != '\r') {
            if (llen + 1U < sizeof(line)) {
                line[llen++] = buf[i];
            }
            i++;
        }
        while (i < read_bytes && (buf[i] == '\n' || buf[i] == '\r')) {
            i++;
        }
        line[llen] = '\0';

        const char *trimmed = line;
        while (*trimmed == ' ') {
            trimmed++;
        }
        if (*trimmed == '\0') {
            continue;
        }
        last_status = shell_execute_line(trimmed);
    }
    script_depth--;
    return last_status;
}

static int run_source(const char *arg) {
    char path[VFS_PATH_MAX];
    (void)next_token(arg, path, sizeof(path));
    if (path[0] == '\0') {
        shell_emit_puts("Usage: source <script_path>\n");
        return -1;
    }
    return shell_source_script(path);
}

static int run_stat(const char *arg) {
    char target[VFS_PATH_MAX];
    (void)next_token(arg, target, sizeof(target));
    if (target[0] == '\0') {
        shell_emit_puts("Usage: stat <name>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }

    struct vfs_file_info info;
    if (vfs_stat(target, &info) != 0) {
        shell_emit_puts("Entry not found: ");
        shell_emit_puts(target);
        shell_emit_puts("\n");
        return -1;
    }

    shell_emit_flag_puts("name=");
    shell_emit_puts(info.name);
    shell_emit_flag_puts(" type=");
    shell_emit_puts((info.type == VFS_TYPE_DIR) ? "dir" : "file");
    shell_emit_flag_puts(" size=");
    shell_emit_put_dec(info.size);
    shell_emit_flag_puts(" sector=");
    shell_emit_put_dec(info.start_sector);
    shell_emit_flag_puts(" flags=");
    shell_emit_put_dec(info.flags);
    shell_emit_puts("\n");
    return 0;
}

static int run_cat(const char *arg) {
    char target[VFS_PATH_MAX];
    (void)next_token(arg, target, sizeof(target));
    if (target[0] == '\0') {
        if (pipe_input_active) {
            shell_emit_puts(pipe_input_buffer);
            if (pipe_input_length == 0 || pipe_input_buffer[pipe_input_length - 1U] != '\n') {
                shell_emit_puts("\n");
            }
            return 0;
        }
        shell_emit_puts("Usage: cat <filename>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }

    char buf[SHELL_CAT_BUF_MAX];
    size_t read_bytes = 0;
    if (vfs_read_file(target, buf, SHELL_CAT_BUF_MAX - 1U, &read_bytes) != 0) {
        shell_emit_puts("File not found: ");
        shell_emit_puts(target);
        shell_emit_puts("\n");
        return -1;
    }

    buf[read_bytes] = '\0';
    shell_emit_puts(buf);
    if (read_bytes == 0 || buf[read_bytes - 1U] != '\n') {
        shell_emit_puts("\n");
    }
    return 0;
}

static int run_write(const char *arg) {
    char filename[VFS_PATH_MAX];
    const char *rest = next_token(arg, filename, sizeof(filename));
    if (filename[0] == '\0') {
        shell_emit_puts("Usage: write <filename> <text>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }

    char payload_buf[SHELL_LINE_MAX];
    unquote_text(rest, payload_buf, sizeof(payload_buf));
    const char *payload = payload_buf;
    size_t content_len = str_len(payload_buf);
    if (content_len == 0 && pipe_input_active) {
        payload = pipe_input_buffer;
        content_len = pipe_input_length;
    }
    if (vfs_write_file(filename, payload, content_len) != 0) {
        shell_emit_puts("Write failed: ");
        shell_emit_puts(filename);
        shell_emit_puts("\n");
        return -1;
    }

    shell_emit_flag_puts("Wrote ");
    shell_emit_put_dec(content_len);
    shell_emit_flag_puts("B to ");
    shell_emit_puts(filename);
    shell_emit_puts("\n");
    return 0;
}

static int run_append(const char *arg) {
    char filename[VFS_PATH_MAX];
    const char *rest = next_token(arg, filename, sizeof(filename));
    if (filename[0] == '\0') {
        shell_emit_puts("Usage: append <filename> <text>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }

    char payload_buf[SHELL_LINE_MAX];
    unquote_text(rest, payload_buf, sizeof(payload_buf));
    const char *payload = payload_buf;
    size_t content_len = str_len(payload_buf);
    if (content_len == 0 && pipe_input_active) {
        payload = pipe_input_buffer;
        content_len = pipe_input_length;
    }
    if (vfs_append_file(filename, payload, content_len) != 0) {
        shell_emit_puts("Append failed: ");
        shell_emit_puts(filename);
        shell_emit_puts("\n");
        return -1;
    }

    shell_emit_flag_puts("Appended ");
    shell_emit_put_dec(content_len);
    shell_emit_flag_puts("B to ");
    shell_emit_puts(filename);
    shell_emit_puts("\n");
    return 0;
}

static int run_truncate(const char *arg) {
    char filename[VFS_PATH_MAX];
    char size_str[32];
    const char *rest = next_token(arg, filename, sizeof(filename));
    (void)next_token(rest, size_str, sizeof(size_str));

    if (filename[0] == '\0' || size_str[0] == '\0') {
        shell_emit_puts("Usage: truncate <filename> <bytes>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }

    size_t new_size = 0;
    if (parse_size_dec(size_str, &new_size) != 0) {
        shell_emit_puts("Usage: truncate <filename> <bytes>\n");
        return -1;
    }

    if (vfs_truncate_file(filename, new_size) != 0) {
        shell_emit_puts("Truncate failed: ");
        shell_emit_puts(filename);
        shell_emit_puts("\n");
        return -1;
    }

    shell_emit_flag_puts("Truncated ");
    shell_emit_puts(filename);
    shell_emit_flag_puts(" to ");
    shell_emit_put_dec(new_size);
    shell_emit_flag_puts("B\n");
    return 0;
}

static int run_rm(const char *arg) {
    char opt[16];
    char target[VFS_PATH_MAX];
    const char *rest = next_token(arg, opt, sizeof(opt));
    if (opt[0] == '\0') {
        shell_emit_puts("Usage: rm [-r] <name>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }

    if (str_equals(opt, "-r")) {
        (void)next_token(rest, target, sizeof(target));
        if (target[0] == '\0') {
            shell_emit_puts("Usage: rm -r <dir>\n");
            return -1;
        }
        if (vfs_rmdir(target, 1) != 0) {
            shell_emit_puts("Remove failed: ");
            shell_emit_puts(target);
            shell_emit_puts("\n");
            return -1;
        }
        shell_emit_puts("Removed recursively ");
        shell_emit_puts(target);
        shell_emit_puts("\n");
        return 0;
    }

    if (vfs_delete_file(opt) != 0) {
        shell_emit_puts("Remove failed: ");
        shell_emit_puts(opt);
        shell_emit_puts("\n");
        return -1;
    }

    shell_emit_puts("Removed ");
    shell_emit_puts(opt);
    shell_emit_puts("\n");
    return 0;
}

static int run_cp(const char *arg) {
    char src_path[VFS_PATH_MAX];
    char dst_path[VFS_PATH_MAX];
    const char *rest = next_token(arg, src_path, sizeof(src_path));
    (void)next_token(rest, dst_path, sizeof(dst_path));

    if (src_path[0] == '\0' || dst_path[0] == '\0') {
        shell_emit_puts("Usage: cp <src> <dst>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }
    if (vfs_copy_file(src_path, dst_path) != 0) {
        shell_emit_puts("Copy failed: ");
        shell_emit_puts(src_path);
        shell_emit_puts(" -> ");
        shell_emit_puts(dst_path);
        shell_emit_puts("\n");
        return -1;
    }

    shell_emit_puts("Copied ");
    shell_emit_puts(src_path);
    shell_emit_puts(" -> ");
    shell_emit_puts(dst_path);
    shell_emit_puts("\n");
    return 0;
}

static int run_mv(const char *arg) {
    char src_path[VFS_PATH_MAX];
    char dst_path[VFS_PATH_MAX];
    const char *rest = next_token(arg, src_path, sizeof(src_path));
    (void)next_token(rest, dst_path, sizeof(dst_path));

    if (src_path[0] == '\0' || dst_path[0] == '\0') {
        shell_emit_puts("Usage: mv <src> <dst>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }
    if (vfs_rename_file(src_path, dst_path) != 0) {
        shell_emit_puts("Move failed: ");
        shell_emit_puts(src_path);
        shell_emit_puts(" -> ");
        shell_emit_puts(dst_path);
        shell_emit_puts("\n");
        return -1;
    }

    shell_emit_puts("Moved ");
    shell_emit_puts(src_path);
    shell_emit_puts(" -> ");
    shell_emit_puts(dst_path);
    shell_emit_puts("\n");
    return 0;
}

static int run_compress(const char *arg) {
    char src_path[VFS_PATH_MAX];
    char dst_path[VFS_PATH_MAX];
    const char *rest = next_token(arg, src_path, sizeof(src_path));
    (void)next_token(rest, dst_path, sizeof(dst_path));

    if (src_path[0] == '\0' || dst_path[0] == '\0') {
        shell_emit_puts("Usage: compress <src> <dst>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }

    size_t comp_size = 0;
    if (vfs_compress_file(src_path, dst_path, &comp_size) != 0) {
        shell_emit_puts("Compress failed: ");
        shell_emit_puts(src_path);
        shell_emit_puts("\n");
        return -1;
    }

    shell_emit_puts("Compressed ");
    shell_emit_puts(src_path);
    shell_emit_puts(" -> ");
    shell_emit_puts(dst_path);
    shell_emit_puts(" (");
    shell_emit_put_dec(comp_size);
    shell_emit_puts("B)\n");
    return 0;
}

static int run_decompress(const char *arg) {
    char src_path[VFS_PATH_MAX];
    char dst_path[VFS_PATH_MAX];
    const char *rest = next_token(arg, src_path, sizeof(src_path));
    (void)next_token(rest, dst_path, sizeof(dst_path));

    if (src_path[0] == '\0' || dst_path[0] == '\0') {
        shell_emit_puts("Usage: decompress <src> <dst>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }

    size_t raw_size = 0;
    if (vfs_decompress_file(src_path, dst_path, &raw_size) != 0) {
        shell_emit_puts("Decompress failed: ");
        shell_emit_puts(src_path);
        shell_emit_puts("\n");
        return -1;
    }

    shell_emit_puts("Decompressed ");
    shell_emit_puts(src_path);
    shell_emit_puts(" -> ");
    shell_emit_puts(dst_path);
    shell_emit_puts(" (");
    shell_emit_put_dec(raw_size);
    shell_emit_puts("B)\n");
    return 0;
}

static int run_mkdir(const char *arg) {
    char target[VFS_PATH_MAX];
    (void)next_token(arg, target, sizeof(target));
    if (target[0] == '\0') {
        shell_emit_puts("Usage: mkdir <dir>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }
    if (vfs_mkdir(target) != 0) {
        shell_emit_puts("Mkdir failed: ");
        shell_emit_puts(target);
        shell_emit_puts("\n");
        return -1;
    }
    shell_emit_puts("Created directory ");
    shell_emit_puts(target);
    shell_emit_puts("\n");
    return 0;
}

static int run_rmdir(const char *arg) {
    char opt[16];
    char target[VFS_PATH_MAX];
    const char *rest = next_token(arg, opt, sizeof(opt));
    if (opt[0] == '\0') {
        shell_emit_puts("Usage: rmdir [-r] <dir>\n");
        return -1;
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }

    int recursive = 0;
    const char *dir_arg = opt;
    if (str_equals(opt, "-r")) {
        recursive = 1;
        (void)next_token(rest, target, sizeof(target));
        dir_arg = target;
    }

    if (dir_arg[0] == '\0') {
        shell_emit_puts("Usage: rmdir [-r] <dir>\n");
        return -1;
    }

    if (vfs_rmdir(dir_arg, recursive) != 0) {
        shell_emit_puts("Rmdir failed: ");
        shell_emit_puts(dir_arg);
        shell_emit_puts("\n");
        return -1;
    }
    shell_emit_puts("Removed directory ");
    shell_emit_puts(dir_arg);
    shell_emit_puts("\n");
    return 0;
}

static int run_cd(const char *arg) {
    char target[VFS_PATH_MAX];
    (void)next_token(arg, target, sizeof(target));
    if (target[0] == '\0') {
        target[0] = '/';
        target[1] = '\0';
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }
    if (vfs_chdir(target) != 0) {
        shell_emit_puts("Directory not found: ");
        shell_emit_puts(target);
        shell_emit_puts("\n");
        return -1;
    }
    return 0;
}

static int run_pwd(void) {
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }
    shell_emit_puts(vfs_getcwd());
    shell_emit_puts("\n");
    return 0;
}

static int run_df(void) {
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }

    struct vfs_usage_info usage;
    if (vfs_get_usage(&usage) != 0) {
        shell_emit_puts("Usage query failed.\n");
        return -1;
    }

    shell_emit_flag_puts("entries=");
    shell_emit_put_dec(usage.used_entries);
    shell_emit_flag_puts("/");
    shell_emit_put_dec(usage.max_entries);
    shell_emit_flag_puts(" sectors=");
    shell_emit_put_dec(usage.allocated_sectors);
    shell_emit_flag_puts(" bytes=");
    shell_emit_put_dec(usage.total_file_bytes);
    shell_emit_puts("\n");
    return 0;
}

static int load_text_input(const char *path, char *buf, size_t cap, size_t *out_len) {
    if (path == 0 || path[0] == '\0') {
        if (!pipe_input_active) {
            return -1;
        }
        size_t n = pipe_input_length;
        if (n + 1U > cap) {
            n = cap - 1U;
        }
        for (size_t i = 0; i < n; i++) {
            buf[i] = pipe_input_buffer[i];
        }
        buf[n] = '\0';
        *out_len = n;
        return 0;
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }
    size_t read_bytes = 0;
    if (vfs_read_file(path, buf, cap - 1U, &read_bytes) != 0) {
        shell_emit_puts("File not found: ");
        shell_emit_puts(path);
        shell_emit_puts("\n");
        return -1;
    }
    buf[read_bytes] = '\0';
    *out_len = read_bytes;
    return 0;
}

static void emit_text_line(const char *start, size_t len) {
    for (size_t i = 0; i < len; i++) {
        shell_emit_putc(start[i]);
    }
    if (len == 0 || start[len - 1U] != '\n') {
        shell_emit_putc('\n');
    }
}

static int run_grep(const char *arg) {
    char token[SHELL_LINE_MAX];
    char pattern[SHELL_LINE_MAX];
    char path[VFS_PATH_MAX];
    int ignore_case = 0;
    int show_numbers = 0;
    int have_pattern = 0;
    const char *cur = arg;
    pattern[0] = '\0';
    path[0] = '\0';

    while (*cur != '\0') {
        cur = next_token(cur, token, sizeof(token));
        if (token[0] == '\0') {
            break;
        }
        if (!have_pattern && str_equals(token, "-i")) {
            ignore_case = 1;
            continue;
        }
        if (!have_pattern && str_equals(token, "-n")) {
            show_numbers = 1;
            continue;
        }
        if (!have_pattern) {
            copy_str(pattern, token, sizeof(pattern));
            have_pattern = 1;
            continue;
        }
        if (path[0] == '\0') {
            copy_str(path, token, sizeof(path));
            continue;
        }
        shell_emit_puts("Usage: grep [-i] [-n] <pattern> [filename]\n");
        return -1;
    }

    if (!have_pattern || pattern[0] == '\0') {
        shell_emit_puts("Usage: grep [-i] [-n] <pattern> [filename]\n");
        return -1;
    }
    if (path[0] == '\0' && !pipe_input_active) {
        shell_emit_puts("Usage: grep [-i] [-n] <pattern> [filename]\n");
        return -1;
    }

    char buf[SHELL_CAT_BUF_MAX];
    size_t len = 0;
    if (load_text_input(path, buf, sizeof(buf), &len) != 0) {
        return -1;
    }

    size_t start = 0;
    size_t line_no = 0;
    for (size_t i = 0; i <= len; i++) {
        if (i == len || buf[i] == '\n') {
            if (i == len && start == len) {
                break;
            }
            line_no++;
            char line[SHELL_CAT_BUF_MAX];
            size_t llen = i - start;
            if (llen + 1U > sizeof(line)) {
                llen = sizeof(line) - 1U;
            }
            for (size_t k = 0; k < llen; k++) {
                line[k] = buf[start + k];
            }
            line[llen] = '\0';
            int matched = ignore_case ? str_contains_icase(line, pattern) : str_contains(line, pattern);
            if (matched) {
                if (show_numbers) {
                    shell_emit_flag_dec(line_no);
                    shell_emit_flag_putc(':');
                }
                emit_text_line(buf + start, (i < len) ? (llen + 1U) : llen);
            }
            start = i + 1U;
            if (i == len) {
                break;
            }
        }
    }
    return 0;
}

static int parse_line_count_args(const char *arg, size_t *out_count, char *out_path, size_t path_cap, const char *usage) {
    *out_count = 10U;
    out_path[0] = '\0';
    char tok[SHELL_LINE_MAX];
    const char *cur = arg;
    while (*cur != '\0') {
        cur = next_token(cur, tok, sizeof(tok));
        if (tok[0] == '\0') {
            break;
        }
        if (str_equals(tok, "-n")) {
            char count_tok[32];
            cur = next_token(cur, count_tok, sizeof(count_tok));
            if (parse_size_dec(count_tok, out_count) != 0) {
                shell_emit_puts(usage);
                return -1;
            }
        } else if (str_starts_with(tok, "-n") && tok[2] != '\0') {
            if (parse_size_dec(tok + 2, out_count) != 0) {
                shell_emit_puts(usage);
                return -1;
            }
        } else if (out_path[0] == '\0') {
            copy_str(out_path, tok, path_cap);
        } else {
            shell_emit_puts(usage);
            return -1;
        }
    }
    return 0;
}

static int run_head(const char *arg) {
    size_t count = 10U;
    char path[VFS_PATH_MAX];
    if (parse_line_count_args(arg, &count, path, sizeof(path), "Usage: head [-n <count>] [filename]\n") != 0) {
        return -1;
    }
    if (path[0] == '\0' && !pipe_input_active) {
        shell_emit_puts("Usage: head [-n <count>] [filename]\n");
        return -1;
    }

    char buf[SHELL_CAT_BUF_MAX];
    size_t len = 0;
    if (load_text_input(path, buf, sizeof(buf), &len) != 0) {
        return -1;
    }

    size_t printed = 0;
    size_t start = 0;
    for (size_t i = 0; i <= len && printed < count; i++) {
        if (i == len || buf[i] == '\n') {
            if (i == len && start == len) {
                break;
            }
            size_t llen = i - start;
            emit_text_line(buf + start, (i < len) ? (llen + 1U) : llen);
            printed++;
            start = i + 1U;
            if (i == len) {
                break;
            }
        }
    }
    return 0;
}

static int run_tail(const char *arg) {
    size_t count = 10U;
    char path[VFS_PATH_MAX];
    if (parse_line_count_args(arg, &count, path, sizeof(path), "Usage: tail [-n <count>] [filename]\n") != 0) {
        return -1;
    }
    if (path[0] == '\0' && !pipe_input_active) {
        shell_emit_puts("Usage: tail [-n <count>] [filename]\n");
        return -1;
    }

    char buf[SHELL_CAT_BUF_MAX];
    size_t len = 0;
    if (load_text_input(path, buf, sizeof(buf), &len) != 0) {
        return -1;
    }

    size_t line_count = 0;
    size_t start = 0;
    for (size_t i = 0; i <= len; i++) {
        if (i == len || buf[i] == '\n') {
            if (i == len && start == len) {
                break;
            }
            line_count++;
            start = i + 1U;
            if (i == len) {
                break;
            }
        }
    }

    size_t skip = (line_count > count) ? (line_count - count) : 0;
    size_t seen = 0;
    start = 0;
    for (size_t i = 0; i <= len; i++) {
        if (i == len || buf[i] == '\n') {
            if (i == len && start == len) {
                break;
            }
            if (seen >= skip) {
                size_t llen = i - start;
                emit_text_line(buf + start, (i < len) ? (llen + 1U) : llen);
            }
            seen++;
            start = i + 1U;
            if (i == len) {
                break;
            }
        }
    }
    return 0;
}

static int run_wc(const char *arg) {
    char path[VFS_PATH_MAX];
    (void)next_token(arg, path, sizeof(path));
    if (path[0] == '\0' && !pipe_input_active) {
        shell_emit_puts("Usage: wc [filename]\n");
        return -1;
    }

    char buf[SHELL_CAT_BUF_MAX];
    size_t len = 0;
    if (load_text_input(path, buf, sizeof(buf), &len) != 0) {
        return -1;
    }

    size_t lines = 0;
    size_t words = 0;
    int in_word = 0;
    for (size_t i = 0; i < len; i++) {
        if (buf[i] == '\n') {
            lines++;
        }
        if (buf[i] == ' ' || buf[i] == '\t' || buf[i] == '\n' || buf[i] == '\r') {
            in_word = 0;
        } else if (!in_word) {
            in_word = 1;
            words++;
        }
    }
    if (len > 0 && buf[len - 1U] != '\n') {
        lines++;
    }

    shell_emit_flag_puts("lines=");
    shell_emit_put_dec(lines);
    shell_emit_flag_puts(" words=");
    shell_emit_put_dec(words);
    shell_emit_flag_puts(" bytes=");
    shell_emit_put_dec(len);
    if (path[0] != '\0') {
        shell_emit_puts(" ");
        shell_emit_puts(path);
    }
    shell_emit_puts("\n");
    return 0;
}

static size_t collect_text_lines(const char *buf, size_t len, char lines[][SHELL_TEXT_LINE_MAX], size_t max_lines) {
    size_t count = 0;
    size_t start = 0;
    for (size_t i = 0; i <= len && count < max_lines; i++) {
        if (i == len || buf[i] == '\n') {
            if (i == len && start == len) {
                break;
            }
            size_t llen = i - start;
            if (llen + 1U > SHELL_TEXT_LINE_MAX) {
                llen = SHELL_TEXT_LINE_MAX - 1U;
            }
            for (size_t k = 0; k < llen; k++) {
                lines[count][k] = buf[start + k];
            }
            lines[count][llen] = '\0';
            count++;
            start = i + 1U;
            if (i == len) {
                break;
            }
        }
    }
    return count;
}

static int run_sort(const char *arg) {
    char token[SHELL_LINE_MAX];
    char path[VFS_PATH_MAX];
    int reverse = 0;
    const char *cur = arg;
    path[0] = '\0';

    while (*cur != '\0') {
        cur = next_token(cur, token, sizeof(token));
        if (token[0] == '\0') {
            break;
        }
        if (str_equals(token, "-r")) {
            reverse = 1;
            continue;
        }
        if (path[0] == '\0') {
            copy_str(path, token, sizeof(path));
            continue;
        }
        shell_emit_puts("Usage: sort [-r] [filename]\n");
        return -1;
    }

    if (path[0] == '\0' && !pipe_input_active) {
        shell_emit_puts("Usage: sort [-r] [filename]\n");
        return -1;
    }

    char buf[SHELL_CAT_BUF_MAX];
    size_t len = 0;
    if (load_text_input(path, buf, sizeof(buf), &len) != 0) {
        return -1;
    }

    static char lines[SHELL_TEXT_LINES_MAX][SHELL_TEXT_LINE_MAX];
    size_t count = collect_text_lines(buf, len, lines, SHELL_TEXT_LINES_MAX);

    for (size_t i = 0; i < count; i++) {
        for (size_t j = i + 1U; j < count; j++) {
            int greater = str_greater_ascii(lines[i], lines[j]);
            int less = str_greater_ascii(lines[j], lines[i]);
            if ((!reverse && greater) || (reverse && less)) {
                char tmp[SHELL_TEXT_LINE_MAX];
                copy_str(tmp, lines[i], sizeof(tmp));
                copy_str(lines[i], lines[j], SHELL_TEXT_LINE_MAX);
                copy_str(lines[j], tmp, SHELL_TEXT_LINE_MAX);
            }
        }
    }

    for (size_t i = 0; i < count; i++) {
        shell_emit_puts(lines[i]);
        shell_emit_putc('\n');
    }
    return 0;
}

static int run_uniq(const char *arg) {
    char token[SHELL_LINE_MAX];
    char path[VFS_PATH_MAX];
    int show_count = 0;
    const char *cur = arg;
    path[0] = '\0';

    while (*cur != '\0') {
        cur = next_token(cur, token, sizeof(token));
        if (token[0] == '\0') {
            break;
        }
        if (str_equals(token, "-c")) {
            show_count = 1;
            continue;
        }
        if (path[0] == '\0') {
            copy_str(path, token, sizeof(path));
            continue;
        }
        shell_emit_puts("Usage: uniq [-c] [filename]\n");
        return -1;
    }

    if (path[0] == '\0' && !pipe_input_active) {
        shell_emit_puts("Usage: uniq [-c] [filename]\n");
        return -1;
    }

    char buf[SHELL_CAT_BUF_MAX];
    size_t len = 0;
    if (load_text_input(path, buf, sizeof(buf), &len) != 0) {
        return -1;
    }

    static char lines[SHELL_TEXT_LINES_MAX][SHELL_TEXT_LINE_MAX];
    size_t count = collect_text_lines(buf, len, lines, SHELL_TEXT_LINES_MAX);
    size_t i = 0;
    while (i < count) {
        size_t run = 1;
        while (i + run < count && str_equals(lines[i], lines[i + run])) {
            run++;
        }
        if (show_count) {
            shell_emit_flag_dec(run);
            shell_emit_flag_putc(' ');
        }
        shell_emit_puts(lines[i]);
        shell_emit_putc('\n');
        i += run;
    }
    return 0;
}

static void resolve_alias_stage(const char *stage, char *out_cmd, size_t cap) {
    while (*stage == ' ') {
        stage++;
    }
    char first_tok[SHELL_ALIAS_NAME_MAX];
    size_t tlen = 0;
    const char *p = stage;
    while (*p != '\0' && *p != ' ') {
        if (tlen + 1U < sizeof(first_tok)) {
            first_tok[tlen++] = *p;
        }
        p++;
    }
    first_tok[tlen] = '\0';

    const char *expansion = shell_get_alias(first_tok);
    if (expansion == 0 || str_equals(first_tok, "unalias")) {
        copy_str(out_cmd, stage, cap);
        return;
    }

    size_t pos = 0;
    for (size_t i = 0; expansion[i] != '\0' && pos + 1U < cap; i++) {
        out_cmd[pos++] = expansion[i];
    }
    if (*p != '\0' && pos + 1U < cap) {
        out_cmd[pos++] = ' ';
        while (*p == ' ') {
            p++;
        }
        for (size_t i = 0; p[i] != '\0' && pos + 1U < cap; i++) {
            out_cmd[pos++] = p[i];
        }
    }
    out_cmd[pos] = '\0';
}

static int run_net(void) {
    struct net_diag_stats stats;
    if (!net_ready()) {
        shell_emit_flag_puts("Network unavailable.\n");
        return -1;
    }
    uint8_t mac[6];
    uint8_t ip[4];
    net_get_mac(mac);
    net_get_ip(ip);
    shell_emit_flag_puts("mac=");
    static const char hex[] = "0123456789ABCDEF";
    for (int i = 0; i < 6; i++) {
        shell_emit_putc(hex[(mac[i] >> 4) & 0x0F]);
        shell_emit_putc(hex[mac[i] & 0x0F]);
        if (i + 1 < 6) {
            shell_emit_flag_putc(':');
        }
    }
    shell_emit_flag_puts(" ip=");
    for (int i = 0; i < 4; i++) {
        shell_emit_put_dec(ip[i]);
        if (i + 1 < 4) {
            shell_emit_flag_putc('.');
        }
    }
    shell_emit_puts("\n");
    uint8_t gateway[4] = {10, 0, 2, 2};
    if (net_ping(gateway) == 0) {
        shell_emit_flag_puts("ping=");
        shell_emit_puts("ok");
        shell_emit_puts("\n");
    } else {
        shell_emit_flag_puts("ping=");
        shell_emit_puts("fail");
        shell_emit_puts("\n");
        return -1;
    }
    const char probe[] = "store";
    if (net_udp_send(gateway, 49152, 9, probe, sizeof(probe) - 1U) == 0) {
        shell_emit_flag_puts("udp=");
        shell_emit_puts("sent");
        shell_emit_puts("\n");
    }
    net_get_diag_stats(&stats);
    shell_emit_raw_puts("net link=");
    bound64_put_dec((uint64_t)stats.link_up);
    shell_emit_raw_puts(" ring=");
    bound64_put_dec((uint64_t)stats.ring_size);
    shell_emit_raw_puts(" rx=");
    bound64_put_dec(stats.rx_packets);
    shell_emit_raw_puts(" tx=");
    bound64_put_dec(stats.tx_packets);
    shell_emit_raw_puts(" socks=");
    bound64_put_dec(net_get_socket_count());
    shell_emit_raw_puts(" arp=");
    bound64_put_dec(stats.arp_entries);
    shell_emit_raw_putc('\n');
    return 0;
}

static int run_bus_command(void) {
    struct bus_diag_info info;
    bus_diag_refresh();
    bus_diag_get(&info);
    shell_emit_raw_puts("bus pci=");
    bound64_put_dec(info.pci_devices);
    shell_emit_raw_puts(" buses=");
    bound64_put_dec(info.pci_buses);
    shell_emit_raw_puts(" acpi=");
    bound64_put_dec((uint64_t)info.acpi_present);
    shell_emit_raw_puts(" tables=");
    bound64_put_dec((uint64_t)info.acpi_tables);
    shell_emit_raw_puts(" scan=");
    bound64_put_dec((uint64_t)info.scan_status);
    shell_emit_raw_putc('\n');
    return 0;
}

static int run_time_command(void) {
    struct rtc_wall_time wall;
    uint64_t ticks = pit_get_ticks();
    uint32_t freq = pit_get_frequency();
    rtc_advance_from_pit(ticks, freq);
    rtc_get_wall(&wall);
    shell_emit_raw_puts("time uptime=");
    bound64_put_dec(rtc_uptime_seconds());
    shell_emit_raw_puts(" ticks=");
    bound64_put_dec(ticks);
    shell_emit_raw_puts(" hz=");
    bound64_put_dec((uint64_t)freq);
    shell_emit_raw_puts(" wall=");
    bound64_put_dec((uint64_t)wall.year);
    shell_emit_raw_putc('-');
    bound64_put_dec((uint64_t)wall.month);
    shell_emit_raw_putc('-');
    bound64_put_dec((uint64_t)wall.day);
    shell_emit_raw_putc(' ');
    bound64_put_dec((uint64_t)wall.hour);
    shell_emit_raw_putc(':');
    bound64_put_dec((uint64_t)wall.minute);
    shell_emit_raw_putc(':');
    bound64_put_dec((uint64_t)wall.second);
    shell_emit_raw_putc('\n');
    return 0;
}

static int run_status_command(void) {
    shell_emit_raw_puts("status last=");
    bound64_put_dec(shell_last_status < 0 ? 1ULL : (uint64_t)shell_last_status);
    shell_emit_raw_puts(" history=");
    bound64_put_dec((uint64_t)history_count);
    shell_emit_raw_puts(" uptime=");
    bound64_put_dec(rtc_uptime_seconds());
    shell_emit_raw_puts(" net=");
    bound64_put_dec(net_ready() ? 1ULL : 0ULL);
    shell_emit_raw_puts(" pci=");
    bound64_put_dec(bus_diag_pci_count());
    shell_emit_raw_putc('\n');
    return 0;
}

static int run_dma_command(void) {
    struct dma_power_stats stats;
    (void)dma_submit(0x1000ULL, 64U, DMA_DIR_TO_DEVICE);
    (void)dma_process();
    (void)dma_set_power_state(PWR_STATE_S0);
    (void)dma_kick_watchdog();
    dma_get_stats(&stats);
    shell_emit_raw_puts("dma ring=");
    bound64_put_dec((uint64_t)dma_ring_depth());
    shell_emit_raw_puts(" xfers=");
    bound64_put_dec(stats.transfers);
    shell_emit_raw_puts(" bytes=");
    bound64_put_dec(stats.bytes);
    shell_emit_raw_puts(" pending=");
    bound64_put_dec(stats.pending);
    shell_emit_raw_puts(" power=");
    bound64_put_dec((uint64_t)stats.power_state);
    shell_emit_raw_puts(" subsys=");
    bound64_put_dec((uint64_t)stats.subsystem_mask);
    shell_emit_raw_puts(" wdog=");
    bound64_put_dec(stats.watchdog_kicks);
    shell_emit_raw_putc('\n');
    (void)audit_record(AUDIT_KIND_DMA, 1U, pit_get_ticks());
    return 0;
}

static int run_audit_command(void) {
    uint64_t ticks = pit_get_ticks();
    (void)audit_record(AUDIT_KIND_PRIV, 1U, ticks);
    (void)audit_record(AUDIT_KIND_SYSCALL, 2U, ticks);
    (void)audit_record(AUDIT_KIND_FAULT, 14U, ticks);
    (void)audit_record(AUDIT_KIND_CONFIG, 3U, ticks);
    shell_emit_raw_puts("audit events=");
    bound64_put_dec(audit_count());
    shell_emit_raw_puts(" dropped=");
    bound64_put_dec(audit_dropped());
    shell_emit_raw_puts(" stamp=");
    bound64_put_dec(audit_next_stamp());
    shell_emit_raw_puts(" ticks=");
    bound64_put_dec(ticks);
    shell_emit_raw_putc('\n');
    return 0;
}

static int run_ipc_command(void) {
    struct ipc_message msg;
    (void)ipc_channel_open(1U, 8U);
    (void)ipc_send(1U, 10U, 20U, 42U, 0xABCDEFULL);
    (void)ipc_recv(1U, 20U, &msg);
    shell_emit_raw_puts("ipc channels=");
    bound64_put_dec((uint64_t)ipc_channel_count());
    shell_emit_raw_puts(" sent=");
    bound64_put_dec(ipc_sent_count());
    shell_emit_raw_puts(" recv=");
    bound64_put_dec(ipc_received_count());
    shell_emit_raw_puts(" queued=");
    bound64_put_dec(ipc_queued_count());
    shell_emit_raw_puts(" tag=");
    bound64_put_dec((uint64_t)msg.tag);
    shell_emit_raw_putc('\n');
    return 0;
}

static int run_sync_command(void) {
    uint32_t mid = 0;
    uint32_t sid = 0;
    uint32_t eid = 0;
    uint32_t bid = 0;
    (void)sync_mutex_create(&mid);
    (void)sync_mutex_acquire(mid, 1U);
    (void)sync_mutex_try(mid, 2U);
    (void)sync_mutex_release(mid, 1U);
    (void)sync_sem_create(1U, &sid);
    (void)sync_sem_wait(sid);
    (void)sync_sem_post(sid);
    (void)sync_event_create(&eid);
    (void)sync_event_raise(eid);
    (void)sync_event_wait(eid);
    (void)sync_barrier_create(2U, &bid);
    (void)sync_barrier_arrive(bid);
    (void)sync_barrier_arrive(bid);
    shell_emit_raw_puts("sync mutex-contend=");
    bound64_put_dec(sync_mutex_contention_total());
    shell_emit_raw_puts(" sem-waits=");
    bound64_put_dec(sync_sem_wait_total());
    shell_emit_raw_puts(" event-raises=");
    bound64_put_dec(sync_event_raise_total());
    shell_emit_raw_puts(" barrier-rel=");
    bound64_put_dec(sync_barrier_release_total());
    shell_emit_raw_putc('\n');
    return 0;
}

static int run_drv_command(void) {
    struct console_session session;
    const struct devreg_entry *entry;
    (void)devreg_open("console");
    (void)devreg_note_write("console", 16ULL);
    (void)console_session_note_key();
    (void)console_session_note_line();
    console_session_get(&session);
    entry = devreg_get(0);
    shell_emit_raw_puts("drv count=");
    bound64_put_dec((uint64_t)devreg_count());
    shell_emit_raw_puts(" name=");
    shell_emit_raw_puts(entry ? entry->name : "-");
    shell_emit_raw_puts(" opens=");
    bound64_put_dec(entry ? entry->opens : 0ULL);
    shell_emit_raw_puts(" echo=");
    bound64_put_dec((uint64_t)session.echo);
    shell_emit_raw_puts(" lines=");
    bound64_put_dec(session.lines);
    shell_emit_raw_puts(" keys=");
    bound64_put_dec(session.keystrokes);
    shell_emit_raw_putc('\n');
    return 0;
}

static int run_coreinv_command(void) {
    (void)coreinv_check();
    shell_emit_raw_puts("coreinv ok=");
    bound64_put_dec((uint64_t)coreinv_ok());
    shell_emit_raw_puts(" faults=");
    bound64_put_dec((uint64_t)coreinv_faults());
    shell_emit_raw_puts(" mask=");
    bound64_put_dec((uint64_t)coreinv_mask());
    shell_emit_raw_puts(" tasks=");
    bound64_put_dec((uint64_t)SCHED_TASK_COUNT);
    shell_emit_raw_puts(" status=");
    bound64_put_dec((uint64_t)coreinv_status());
    shell_emit_raw_putc('\n');
    return 0;
}

static int run_inv_command(void) {
    (void)inv_run();
    shell_emit_raw_puts("inv ok=");
    bound64_put_dec((uint64_t)coreinv_ok());
    shell_emit_raw_puts(" faults=");
    bound64_put_dec((uint64_t)coreinv_faults());
    shell_emit_raw_puts(" status=");
    bound64_put_dec((uint64_t)coreinv_status());
    shell_emit_raw_putc('\n');
    return 0;
}

static int run_con_command(void) {
    const struct condiag_state *st;
    condiag_note_capture(shell_is_capturing() ? 1U : 0U);
    condiag_note_edit(0U);
    (void)console_session_note_line();
    st = condiag_get();
    shell_emit_raw_puts("con echo=");
    bound64_put_dec((uint64_t)(st ? st->echo : 0U));
    shell_emit_raw_puts(" cols=");
    bound64_put_dec((uint64_t)(st ? st->cols : 0U));
    shell_emit_raw_puts(" rows=");
    bound64_put_dec((uint64_t)(st ? st->rows : 0U));
    shell_emit_raw_puts(" ansi=");
    bound64_put_dec((uint64_t)(st ? st->ansi : 0U));
    shell_emit_raw_puts(" color=");
    bound64_put_dec((uint64_t)(st ? st->color : 0U));
    shell_emit_raw_puts(" capture=");
    bound64_put_dec((uint64_t)(st ? st->capture : 0U));
    shell_emit_raw_puts(" scroll=");
    bound64_put_dec((uint64_t)(st ? st->scrollback : 0U));
    shell_emit_raw_puts(" pitch=");
    bound64_put_dec((uint64_t)(st ? st->gpu_pitch : 0U));
    shell_emit_raw_puts(" bpp=");
    bound64_put_dec((uint64_t)(st ? st->gpu_bpp : 0U));
    shell_emit_raw_puts(" frames=");
    bound64_put_dec(st ? st->gpu_frames : 0ULL);
    shell_emit_raw_puts(" gap=");
    bound64_put_dec(st ? st->cell_gap : 0ULL);
    shell_emit_raw_puts(" word=");
    bound64_put_dec(st ? st->cell_word : 0ULL);
    shell_emit_raw_puts(" lead=");
    bound64_put_dec(st ? st->cell_lead : 0ULL);
    shell_emit_raw_puts(" adv=");
    bound64_put_dec(st ? st->cell_adv : 0ULL);
    shell_emit_raw_puts(" margin=");
    bound64_put_dec(st ? st->margin_left : 0ULL);
    shell_emit_raw_puts(",");
    bound64_put_dec(st ? st->margin_top : 0ULL);
    shell_emit_raw_puts(" status=");
    bound64_put_dec((uint64_t)(st ? st->status : 1U));
    shell_emit_raw_putc('\n');
    return 0;
}

static int run_type_command(void) {
    const struct textmetric_state *st;
    (void)textmetric_set_glyph(8ULL, 8ULL);
    (void)textmetric_set_spacing(TEXTMETRIC_GAP_DEFAULT, TEXTMETRIC_WORD_DEFAULT, TEXTMETRIC_LEAD_DEFAULT);
    (void)textmetric_set_margins(TEXTMETRIC_MARGIN_DEFAULT, TEXTMETRIC_MARGIN_DEFAULT,
                                 TEXTMETRIC_MARGIN_DEFAULT, TEXTMETRIC_MARGIN_DEFAULT);
    st = textmetric_get();
    shell_emit_raw_puts("type gw=");
    bound64_put_dec(st ? st->glyph_w : 0ULL);
    shell_emit_raw_puts(" gh=");
    bound64_put_dec(st ? st->glyph_h : 0ULL);
    shell_emit_raw_puts(" adv=");
    bound64_put_dec(st ? st->char_adv : 0ULL);
    shell_emit_raw_puts(" gap=");
    bound64_put_dec(st ? st->char_gap : 0ULL);
    shell_emit_raw_puts(" word=");
    bound64_put_dec(st ? st->word_gap : 0ULL);
    shell_emit_raw_puts(" lead=");
    bound64_put_dec(st ? st->line_leading : 0ULL);
    shell_emit_raw_puts(" margin=");
    bound64_put_dec(st ? st->margin_left : 0ULL);
    shell_emit_raw_puts(",");
    bound64_put_dec(st ? st->margin_top : 0ULL);
    shell_emit_raw_puts(",");
    bound64_put_dec(st ? st->margin_right : 0ULL);
    shell_emit_raw_puts(",");
    bound64_put_dec(st ? st->margin_bottom : 0ULL);
    shell_emit_raw_puts(" wrap=");
    bound64_put_dec(st ? st->wrap_width : 0ULL);
    shell_emit_raw_puts(",");
    bound64_put_dec(st ? st->wrap_height : 0ULL);
    shell_emit_raw_puts(" pitch=");
    bound64_put_dec(st ? st->pitch : 0ULL);
    shell_emit_raw_puts(" off=");
    bound64_put_dec(textmetric_pixel_offset(2ULL, 1ULL));
    shell_emit_raw_puts(" status=");
    bound64_put_dec((uint64_t)(st ? st->status : 1U));
    shell_emit_raw_putc('\n');
    return 0;
}

static int run_term_command(void) {
    uint32_t i;
    const struct termout_state *st;
    (void)termout_set_flags(TERMOUT_FLAG_WRAP | TERMOUT_FLAG_SCROLL | TERMOUT_FLAG_ANSI);
    (void)termout_set_color(7U, 0U);
    (void)termout_clear();
    {
        uint32_t width = (uint32_t)(TERMOUT_COLS - (TERMOUT_PAD_X * 2U));
        if (width == 0U) {
            width = TERMOUT_COLS;
        }
        for (i = 0U; i < width; i++) {
            (void)termout_put('T');
        }
    }
    termout_refresh();
    st = termout_get();
    shell_emit_raw_puts("term wrap=");
    bound64_put_dec((uint64_t)((st && (st->flags & TERMOUT_FLAG_WRAP)) ? 1U : 0U));
    shell_emit_raw_puts(" scroll=");
    bound64_put_dec((uint64_t)((st && (st->flags & TERMOUT_FLAG_SCROLL)) ? 1U : 0U));
    shell_emit_raw_puts(" ansi=");
    bound64_put_dec((uint64_t)(st ? st->ansi : 0U));
    shell_emit_raw_puts(" dirty=");
    bound64_put_dec((uint64_t)(st ? st->dirty_rows : 0U));
    shell_emit_raw_puts(" wraps=");
    bound64_put_dec((uint64_t)(st ? st->wraps : 0U));
    shell_emit_raw_puts(" scrollback=");
    bound64_put_dec((uint64_t)(st ? st->scrollback_lines : 0U));
    shell_emit_raw_puts(" off=");
    bound64_put_dec(termout_pixel_offset(2ULL, 1ULL));
    shell_emit_raw_puts(" ch=");
    bound64_put_dec((uint64_t)(termout_cell(TERMOUT_PAD_Y, TERMOUT_PAD_X)
                                   ? termout_cell(TERMOUT_PAD_Y, TERMOUT_PAD_X)->ch
                                   : 0U));
    shell_emit_raw_puts(" status=");
    bound64_put_dec((uint64_t)(st ? st->status : 1U));
    shell_emit_raw_putc('\n');
    return 0;
}

static int run_klog_command(void) {
    const struct klog_state *st;
    const struct klog_entry *entry;
    (void)klog_write(KLOG_LEVEL_INFO, 1U, "shell");
    (void)klog_write(KLOG_LEVEL_WARN, 2U, "term");
    st = klog_get_state();
    entry = klog_get(klog_count() > 0U ? (uint32_t)(klog_count() - 1U) : 0U);
    shell_emit_raw_puts("klog count=");
    bound64_put_dec((uint64_t)(st ? st->count : 0U));
    shell_emit_raw_puts(" dropped=");
    bound64_put_dec((uint64_t)(st ? st->dropped : 0U));
    shell_emit_raw_puts(" seq=");
    bound64_put_dec((uint64_t)(st ? st->sequence : 0U));
    shell_emit_raw_puts(" level=");
    bound64_put_dec((uint64_t)(st ? st->last_level : 0U));
    shell_emit_raw_puts(" uptime=");
    bound64_put_dec(entry ? entry->uptime_sec : 0ULL);
    shell_emit_raw_puts(" ticks=");
    bound64_put_dec(entry ? entry->pit_ticks : 0ULL);
    shell_emit_raw_puts(" wall=");
    bound64_put_dec(entry ? (uint64_t)entry->hour : 0ULL);
    shell_emit_raw_puts(":");
    bound64_put_dec(entry ? (uint64_t)entry->minute : 0ULL);
    shell_emit_raw_puts(":");
    bound64_put_dec(entry ? (uint64_t)entry->second : 0ULL);
    shell_emit_raw_puts(" tag=");
    shell_emit_raw_puts(entry && entry->tag[0] != '\0' ? entry->tag : "-");
    shell_emit_raw_puts(" status=");
    bound64_put_dec((uint64_t)(st ? st->status : 1U));
    shell_emit_raw_putc('\n');
    return 0;
}

static void shell_suggest_commands(const char *cmd) {
    size_t shown = 0;
    size_t i;
    if (cmd == 0 || cmd[0] == '\0') {
        return;
    }
    shell_set_color_role(COLOR_WARN);
    shell_emit_puts("suggestions:");
    shell_reset_color_role();
    for (i = 0; i < SHELL_COMMAND_COUNT && shown < 5U; i++) {
        if (str_starts_with(shell_command_names[i], cmd) ||
            (cmd[0] != '\0' && shell_command_names[i][0] == cmd[0])) {
            shell_emit_puts(" ");
            shell_set_color_role(COLOR_COMMAND);
            shell_emit_puts(shell_command_names[i]);
            shell_reset_color_role();
            shown++;
        }
    }
    if (shown == 0U) {
        shell_emit_puts(" none");
    }
    shell_emit_puts("\n");
}

static int run_store(const char *arg) {
    while (arg != 0 && *arg == ' ') {
        arg++;
    }
    if (arg == 0 || arg[0] == '\0') {
        store_set_session_active(1);
        return 0;
    }
    return store_execute_command(arg);
}

static int run_app(const char *arg) {
    char name[32];
    const char *rest = next_token(arg, name, sizeof(name));
    if (name[0] == '\0') {
        shell_emit_flag_puts("Usage: app <name>\n");
        return -1;
    }
    if (store_launch_registered_app(name, rest) != 0) {
        shell_emit_flag_puts("App not found: ");
        shell_emit_puts(name);
        shell_emit_puts("\n");
        return -1;
    }
    return 0;
}

static int dispatch_single_command(const char *cmd);

static int execute_single_command(const char *cmd) {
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

static int dispatch_single_command(const char *cmd) {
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
        shell_emit_puts("help, man, uptime, ticks, meminfo, memory, memtest, memview, pci, disks, readtest, ls, find, repeat, history, hsearch, set, env, alias, unalias, source, stat, cat, write, append, truncate, rm, cp, mv, compress, decompress, mkdir, rmdir, cd, pwd, df, grep, head, tail, wc, sort, uniq, net, bus, time, status, dma, audit, ipc, sync, drv, coreinv, inv, con, type, term, klog, dmesg, theme, tty, split, top, cpuinfo, fsview, netstat, perf, store, app, clear, whoami, id, user, su, chmod, chown, cpu, smp, mem, gpu, arch, width, bound64, exc, pf, sched, tasks, sleep, ring, usermode, syscall, blk, rfs");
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

static int flush_redirected_output(enum redirect_mode mode, const char *target_file) {
    if (mode == REDIRECT_NONE) {
        return 0;
    }
    if (!vfs_is_mounted() || target_file[0] == '\0') {
        console_puts("Redirection failed: ");
        console_puts(target_file);
        console_puts("\n");
        return -1;
    }
    int rc = 0;
    if (mode == REDIRECT_APPEND) {
        rc = vfs_append_file(target_file, capture_buffer, capture_length);
    } else {
        rc = vfs_write_file(target_file, capture_buffer, capture_length);
    }
    if (rc != 0) {
        console_puts("Redirection write failed: ");
        console_puts(target_file);
        console_puts("\n");
        return -1;
    }
    return 0;
}

static int execute_pipeline_stage(const char *stage_expr) {
    char segs[4][SHELL_STAGE_MAX];
    size_t seg_count = 0;
    const char *p = stage_expr;

    while (*p != '\0' && seg_count < 4U) {
        while (*p == ' ') {
            p++;
        }
        size_t slen = 0;
        const char *seg_start = p;
        while (*p != '\0' && !(*p == '|' && char_is_syntax(seg_start, (size_t)(p - seg_start)))) {
            if (slen + 1U < SHELL_STAGE_MAX) {
                segs[seg_count][slen++] = *p;
            }
            p++;
        }
        while (slen > 0 && segs[seg_count][slen - 1U] == ' ') {
            slen--;
        }
        segs[seg_count][slen] = '\0';
        seg_count++;
        if (*p == '|') {
            p++;
        }
    }

    int last_status = 0;
    pipe_input_active = 0;
    pipe_input_length = 0;
    pipe_input_buffer[0] = '\0';

    for (size_t s = 0; s < seg_count; s++) {
        char pure_cmd[SHELL_STAGE_MAX];
        char redir_file[VFS_PATH_MAX];
        enum redirect_mode rmode = REDIRECT_NONE;
        split_redirection(segs[s], pure_cmd, sizeof(pure_cmd), &rmode, redir_file, sizeof(redir_file));

        int has_next_pipe = ((s + 1U) < seg_count) ? 1 : 0;
        if (has_next_pipe || rmode != REDIRECT_NONE) {
            capture_buffer[0] = '\0';
            capture_length = 0;
            capture_active = 1;
            int cmd_status = execute_single_command(pure_cmd);
            capture_active = 0;

            if (cmd_status != 0) {
                last_status = cmd_status;
                break;
            }
            if (rmode != REDIRECT_NONE) {
                last_status = flush_redirected_output(rmode, redir_file);
                if (last_status != 0) {
                    break;
                }
            }
            if (has_next_pipe) {
                copy_str(pipe_input_buffer, capture_buffer, sizeof(pipe_input_buffer));
                pipe_input_length = str_len(pipe_input_buffer);
                pipe_input_active = 1;
            } else {
                pipe_input_active = 0;
                pipe_input_length = 0;
                pipe_input_buffer[0] = '\0';
            }
        } else {
            plain_output = pipe_input_active ? 1 : 0;
            last_status = execute_single_command(pure_cmd);
            plain_output = 0;
            pipe_input_active = 0;
            pipe_input_length = 0;
            pipe_input_buffer[0] = '\0';
        }
    }

    pipe_input_active = 0;
    pipe_input_length = 0;
    pipe_input_buffer[0] = '\0';
    return last_status;
}

int shell_execute_line(const char *line) {
    int shell_locked = 0;
    if (!smp_dispatch_active()) {
        spinlock_acquire(&shell_lock);
        shell_locked = 1;
    }
    if (line == 0 || *line == '\0') {
        if (shell_locked) {
            spinlock_release(&shell_lock);
        }
        return 0;
    }

    char expanded[SHELL_LINE_MAX];
    expand_vars(line, expanded, sizeof(expanded));

    char globbed[SHELL_LINE_MAX];
    expand_globs_in_line(expanded, globbed, sizeof(globbed));
    record_history(globbed);
    (void)job_notify_exits();

    char stage[SHELL_STAGE_MAX];
    enum chain_op op = CHAIN_END;
    const char *cursor = globbed;
    int last_status = 0;
    int skip_next_if_and = 0;

    while (*cursor != '\0') {
        cursor = next_chain_stage(cursor, stage, sizeof(stage), &op);
        if (stage[0] == '\0') {
            if (op == CHAIN_END) {
                break;
            }
            continue;
        }

        if (!skip_next_if_and) {
            if (strip_job_background(stage)) {
                int job_id = job_launch(stage, 1U);
                const struct job_record *entry = job_id > 0 ? job_find((uint32_t)job_id) : 0;
                last_status = job_id < 1 ? 1 : 0;
                shell_emit_raw_puts("[");
                bound64_put_dec(job_id < 0 ? 0ULL : (uint64_t)job_id);
                shell_emit_raw_puts("] pid=");
                bound64_put_dec(entry ? (uint64_t)entry->pid : 0ULL);
                shell_emit_raw_putc('\n');
            } else {
                last_status = execute_pipeline_stage(stage);
            }
        } else {
            skip_next_if_and = 0;
        }

        if (op == CHAIN_AND && last_status != 0) {
            skip_next_if_and = 1;
        } else if (op == CHAIN_SEQ) {
            skip_next_if_and = 0;
        }
    }

    shell_last_status = last_status;
    if (shell_locked) {
        spinlock_release(&shell_lock);
    }
    return last_status;
}

void shell_init(void) {
    spinlock_init(&shell_lock);
    auth_init();
    store_init();
    line_length = 0;
    cursor_pos = 0;
    line_buffer[0] = '\0';
    escape_state = ESC_NONE;
    history_count = 0;
    history_nav_index = -1;
    continue_length = 0;
    continue_buffer[0] = '\0';
    history_search_active = 0;
    script_depth = 0;
    capture_active = 0;
    plain_output = 0;
    capture_length = 0;
    capture_buffer[0] = '\0';
    active_color_role = COLOR_DEFAULT;
    pipe_input_active = 0;
    pipe_input_length = 0;
    pipe_input_buffer[0] = '\0';
    for (size_t i = 0; i < SHELL_ENV_MAX; i++) {
        env_table[i].active = 0;
        env_table[i].name[0] = '\0';
        env_table[i].value[0] = '\0';
    }
    for (size_t i = 0; i < SHELL_ALIAS_MAX; i++) {
        alias_table[i].active = 0;
        alias_table[i].name[0] = '\0';
        alias_table[i].expansion[0] = '\0';
    }
    (void)shell_set_alias("memory", "mem");
    termhelp_init();
    termsess_init();
    termdiag_init();
    (void)termlog_write(TERMLOG_INFO, 1U, "shell", "boot");
    shell_emit_variant_identity();
    print_prompt();
    if (vfs_is_mounted()) {
        (void)shell_source_script(SHELL_ALIASES_FILE);
    }
}

void shell_handle_char(char c) {
    if (escape_state == ESC_NONE && c == 0x1B) {
        escape_state = ESC_BRACKET;
        return;
    }
    if (escape_state == ESC_BRACKET) {
        if (c == '[') {
            return;
        }
        escape_state = ESC_NONE;
        if (c == 'A') {
            if (history_count > 0) {
                int next_idx = (history_nav_index < 0)
                    ? (int)(history_count - 1U)
                    : ((history_nav_index > 0) ? (history_nav_index - 1) : 0);
                load_history_into_line(next_idx);
            }
            return;
        }
        if (c == 'B') {
            if (history_nav_index >= 0) {
                int next_idx = history_nav_index + 1;
                if ((size_t)next_idx >= history_count) {
                    load_history_into_line(-1);
                } else {
                    load_history_into_line(next_idx);
                }
            }
            return;
        }
        if (c == 'D') {
            if (cursor_pos > 0U) {
                cursor_pos--;
                console_putc('\b');
            }
            return;
        }
        if (c == 'C') {
            if (cursor_pos < line_length) {
                console_putc(line_buffer[cursor_pos]);
                cursor_pos++;
            }
            return;
        }
        return;
    }

    if (c == '\t') {
        handle_tab_completion();
        return;
    }

    if (c == 0x12) {
        size_t i;
        history_search_active = 1;
        line_buffer[line_length] = '\0';
        for (i = history_count; i > 0U; i--) {
            if (line_length == 0U || str_starts_with(history_entries[i - 1U], line_buffer)) {
                load_history_into_line((int)(i - 1U));
                history_search_active = 0;
                return;
            }
        }
        history_search_active = 0;
        return;
    }

    if (c == '\n' || c == '\r') {
        console_putc('\n');
        line_buffer[line_length] = '\0';
        history_nav_index = -1;
        if (line_length > 0U && line_buffer[line_length - 1U] == '\\') {
            unsigned int n = line_length - 1U;
            unsigned int i;
            for (i = 0; i < n && continue_length + 1U < SHELL_LINE_MAX; i++) {
                continue_buffer[continue_length++] = line_buffer[i];
            }
            continue_buffer[continue_length] = '\0';
            line_length = 0;
            cursor_pos = 0;
            line_buffer[0] = '\0';
            print_prompt();
            return;
        }
        if (continue_length > 0U) {
            unsigned int i;
            for (i = 0; i < line_length && continue_length + 1U < SHELL_LINE_MAX; i++) {
                continue_buffer[continue_length++] = line_buffer[i];
            }
            continue_buffer[continue_length] = '\0';
            (void)shell_execute_line(continue_buffer);
            continue_length = 0;
            continue_buffer[0] = '\0';
        } else {
            (void)shell_execute_line(line_buffer);
        }
        line_length = 0;
        cursor_pos = 0;
        line_buffer[0] = '\0';
        print_prompt();
        return;
    }

    if (c == '\b' || c == 0x7F) {
        if (cursor_pos > 0U && line_length > 0U) {
            unsigned int prev_len = line_length;
            unsigned int prev_cursor = cursor_pos;
            for (unsigned int i = cursor_pos - 1U; i + 1U < line_length; i++) {
                line_buffer[i] = line_buffer[i + 1U];
            }
            line_length--;
            cursor_pos--;
            line_buffer[line_length] = '\0';
            redraw_input_line(prev_len, prev_cursor);
        }
        return;
    }

    if (line_length + 1U < SHELL_LINE_MAX) {
        unsigned int prev_len = line_length;
        unsigned int prev_cursor = cursor_pos;
        for (unsigned int i = line_length; i > cursor_pos; i--) {
            line_buffer[i] = line_buffer[i - 1U];
        }
        line_buffer[cursor_pos] = c;
        line_length++;
        cursor_pos++;
        line_buffer[line_length] = '\0';
        redraw_input_line(prev_len, prev_cursor);
    }
}
