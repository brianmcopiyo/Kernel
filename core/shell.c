#include "shell/internal.h"

spinlock_t shell_lock;
char line_buffer[SHELL_LINE_MAX];
unsigned int line_length = 0;
unsigned int cursor_pos = 0;
enum esc_state escape_state = ESC_NONE;

char history_entries[SHELL_HISTORY_MAX][SHELL_LINE_MAX];
size_t history_count = 0;
int history_nav_index = -1;
char continue_buffer[SHELL_LINE_MAX];
unsigned int continue_length = 0;
int history_search_active = 0;

struct shell_env_entry env_table[SHELL_ENV_MAX];
struct shell_alias_entry alias_table[SHELL_ALIAS_MAX];
unsigned int script_depth = 0;

char capture_buffer[SHELL_CAT_BUF_MAX];
size_t capture_length = 0;
int capture_active = 0;
int plain_output = 0;

char pipe_input_buffer[SHELL_CAT_BUF_MAX];
size_t pipe_input_length = 0;
int pipe_input_active = 0;
int shell_last_status = 0;

enum shell_color_role active_color_role = COLOR_DEFAULT;

const char *const shell_command_names[] = {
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
    "gui",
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

const size_t shell_command_count = sizeof(shell_command_names) / sizeof(shell_command_names[0]);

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
    if (line_length >= SHELL_LINE_MAX) {
        line_length = SHELL_LINE_MAX - 1U;
        line_buffer[line_length] = '\0';
    }
    if (cursor_pos > line_length) {
        cursor_pos = line_length;
    }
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
