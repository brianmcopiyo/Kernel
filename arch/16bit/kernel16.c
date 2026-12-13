#include "kernel16_internal.h"

uint16_t g_reg16_ax = 0u;
uint16_t g_reg16_cs = 0x07C0u;
uint16_t g_reg16_ip = 0x0000u;
uint16_t g_reg16_ds = 0x1000u;
uint16_t g_reg16_si = 0x0000u;
uint16_t g_reg16_sp = 0xFFFEu;
char g_line16[128];
size_t g_len16 = 0;
int g_store16_session = 0;

int eq16(const char *a, const char *b) {
    size_t i = 0;
    while (a && b && a[i] && b[i]) {
        if (a[i] != b[i]) {
            return 0;
        }
        i++;
    }
    return (a && b) ? (a[i] == b[i]) : 0;
}

int starts16(const char *s, const char *p) {
    size_t i = 0;
    while (s && p && p[i]) {
        if (s[i] != p[i]) {
            return 0;
        }
        i++;
    }
    return p && p[i] == '\0';
}

void print_ident16(void) {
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

void init16_state(void) {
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

int auth16_execute(const char *line) {
    if (eq16(line, "whoami") || eq16(line, "id")) {
        console_puts("root\n");
        return 0;
    }
    return -1;
}

int store16_execute(const char *line) {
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

int parse16_u32(const char *s, uint32_t *out) {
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

int builtin16_dispatch(const char *line) {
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
    int rc;
    if (!line) {
        return 0;
    }
    while (*line == ' ') {
        line++;
    }
    if (!*line) {
        return 0;
    }
    rc = cmd16_sys(line);
    if (rc != 1) {
        return rc;
    }
    rc = cmd16_hw(line);
    if (rc != 1) {
        return rc;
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
    if (g_len16 >= sizeof(g_line16)) {
        g_len16 = sizeof(g_line16) - 1U;
    }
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
