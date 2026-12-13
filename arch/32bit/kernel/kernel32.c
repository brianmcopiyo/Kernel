#include "internal.h"

uint32_t g_reg32_cr3 = 0xC0000000u;
uint32_t g_reg32_esp = 0xC00FF000u;
uint64_t g_desc32_code = 0u;
uint64_t g_desc32_data = 0u;
char g_line32[128];
size_t g_len32 = 0;
int g_store32_session = 0;

int eq32(const char *a, const char *b) {
    size_t i = 0;
    while (a && b && a[i] && b[i]) {
        if (a[i] != b[i]) {
            return 0;
        }
        i++;
    }
    return (a && b) ? (a[i] == b[i]) : 0;
}

int starts32(const char *s, const char *p) {
    size_t i = 0;
    while (s && p && p[i]) {
        if (s[i] != p[i]) {
            return 0;
        }
        i++;
    }
    return p && p[i] == '\0';
}

void print_ident32(void) {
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

void put_hex32(uint32_t value) {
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

void init32_state(void) {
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
    gui32_init();
}

int auth32_execute(const char *line) {
    if (eq32(line, "whoami") || eq32(line, "id")) {
        console_puts("root\n");
        return 0;
    }
    return -1;
}

int store32_execute(const char *line) {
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

int parse32_u32(const char *s, uint32_t *out) {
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

int builtin32_dispatch(const char *line) {
    if (eq32(line, "help")) {
        console_puts("arch width page32 map32 bound32 exc32 pf32 sched32 tick32 sleep32 bg32 jobs32 wait32 ring32 syscall32 blk32 fs32 net32 bus32 dma32 audit32 ipc32 sync32 drv32 core32 inv32 fb32 gpu32 type32 term32 search32 theme32 filter32 table32 gui32 ui32 store\n");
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
    rc = cmd32_sys(line);
    if (rc != 1) {
        return rc;
    }
    rc = cmd32_hw(line);
    if (rc != 1) {
        return rc;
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
    if (g_len32 >= sizeof(g_line32)) {
        g_len32 = sizeof(g_line32) - 1U;
    }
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
    if (framebuffer_init(framebuffer_request.response) == 0) {
        console_init(0xE6EDF3U, 0x141820U);
        console_set_framebuffer_output(0);
        (void)gui32_desktop_present();
        console_set_framebuffer_output(1);
    } else {
        console_init(0xE6EDF3U, 0x141820U);
    }
    shell_init();
    for (;;) {
        char c;
        if (uart16550_try_getc(COM1_BASE_PORT, &c)) {
            shell_handle_char(c);
        }
    }
}
