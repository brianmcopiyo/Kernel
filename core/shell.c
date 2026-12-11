#include "shell.h"
#include "../arch/x86_64/pit.h"
#include "../drivers/console/console.h"
#include "../mm/pmm.h"

#define SHELL_LINE_MAX 128U

static char line_buffer[SHELL_LINE_MAX];
static unsigned int line_length = 0;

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

static void print_prompt(void) {
    console_puts("> ");
}

static void execute_command(const char *cmd) {
    if (*cmd == '\0') {
        return;
    }

    if (str_equals(cmd, "help")) {
        console_puts("Commands: help, uptime, ticks, meminfo, clear\n");
    } else if (str_equals(cmd, "uptime")) {
        uint64_t ticks = pit_get_ticks();
        uint32_t freq = pit_get_frequency();
        uint64_t seconds = (freq > 0U) ? (ticks / freq) : 0U;
        console_put_dec(seconds);
        console_puts("s\n");
    } else if (str_equals(cmd, "ticks")) {
        console_put_dec(pit_get_ticks());
        console_puts("\n");
    } else if (str_equals(cmd, "meminfo")) {
        struct pmm_stats stats = pmm_get_stats();
        console_puts("Total pages: ");
        console_put_dec(stats.total_pages);
        console_puts(" Free pages: ");
        console_put_dec(stats.free_pages);
        console_puts("\n");
    } else if (str_equals(cmd, "clear")) {
        console_init(0xE6EDF3U, 0x141820U);
    } else {
        console_puts("Unknown command: ");
        console_puts(cmd);
        console_puts("\n");
    }
}

void shell_init(void) {
    line_length = 0;
    line_buffer[0] = '\0';
    print_prompt();
}

void shell_handle_char(char c) {
    if (c == '\n' || c == '\r') {
        console_putc('\n');
        line_buffer[line_length] = '\0';
        execute_command(line_buffer);
        line_length = 0;
        line_buffer[0] = '\0';
        print_prompt();
        return;
    }

    if (c == '\b') {
        if (line_length > 0U) {
            line_length--;
            line_buffer[line_length] = '\0';
            console_putc('\b');
        }
        return;
    }

    if (line_length + 1U < SHELL_LINE_MAX) {
        line_buffer[line_length++] = c;
        line_buffer[line_length] = '\0';
        console_putc(c);
    }
}
