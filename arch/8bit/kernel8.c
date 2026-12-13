#include "kernel8_internal.h"

uint8_t g_reg8_accum = 0u;
uint8_t g_reg8_bank = 0u;
uint8_t g_reg8_sp = 0xFFu;
uint8_t g_reg8_flags = 0u;
uint8_t g_ram8[256];
char g_line8[128];
size_t g_len8 = 0;
int g_store8_session = 0;

int eq8(const char *a, const char *b) {
    size_t i = 0;
    while (a && b && a[i] && b[i]) {
        if (a[i] != b[i]) {
            return 0;
        }
        i++;
    }
    return (a && b) ? (a[i] == b[i]) : 0;
}

int starts8(const char *s, const char *p) {
    size_t i = 0;
    while (s && p && p[i]) {
        if (s[i] != p[i]) {
            return 0;
        }
        i++;
    }
    return p && p[i] == '\0';
}

void emit8_u8(uint8_t v) {
    console_put_dec((unsigned long long)v);
}

void print_ident8(void) {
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

void init8_state(void) {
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

int auth8_execute(const char *line) {
    if (eq8(line, "whoami") || eq8(line, "id")) {
        console_puts("root\n");
        return 0;
    }
    return -1;
}

int store8_execute(const char *line) {
    size_t n = 0;
    if (!line) {
        return -1;
    }
    while (line[n]) {
        n++;
        if (n >= sizeof(g_line8)) {
            return -1;
        }
    }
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

int parse8_u16(const char *s, uint16_t *out) {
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

int builtin8_dispatch(const char *line) {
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
    rc = cmd8_sys(line);
    if (rc != 1) {
        return rc;
    }
    rc = cmd8_hw(line);
    if (rc != 1) {
        return rc;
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
    if (g_len8 >= sizeof(g_line8)) {
        g_len8 = sizeof(g_line8) - 1U;
    }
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
