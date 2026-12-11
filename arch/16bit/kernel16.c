#include "width.h"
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

static int builtin16_dispatch(const char *line) {
    if (eq16(line, "help")) {
        console_puts("arch width segs16 step16 store\n");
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
        console_puts(" cs:ip=");
        console_put_dec(variant_cs_ip(g_reg16_cs, g_reg16_ip));
        console_puts(" ds:si=");
        console_put_dec(variant_ds_si(g_reg16_ds, g_reg16_si));
        console_puts(" sp=");
        console_put_dec(g_reg16_sp);
        console_putc('\n');
        return 0;
    }
    if (starts16(line, "step16 ")) {
        uint16_t d = variant_offset16((uint32_t)(unsigned char)(line[7] ? line[7] : 2));
        g_reg16_ip = variant_offset16_add(g_reg16_ip, d);
        g_reg16_si = variant_para_align16(variant_offset16_add(g_reg16_si, d));
        g_reg16_ax = variant_mask16((uint32_t)g_reg16_ax + (uint32_t)d);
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
