#include "width.h"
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

static void init32_state(void) {
    g_reg32_cr3 = 0xC0000000u;
    g_reg32_esp = 0xC00FF000u;
    g_desc32_code = variant_descriptor_pack(0u, 0xFFFFFu, 0x9Au, 0xCu);
    g_desc32_data = variant_descriptor_pack(0u, 0xFFFFFu, 0x92u, 0xCu);
    g_len32 = 0;
    g_store32_session = 0;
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

static int builtin32_dispatch(const char *line) {
    if (eq32(line, "help")) {
        console_puts("arch width page32 map32 store\n");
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
        uint32_t aligned = variant_page_align(g_reg32_cr3);
        console_puts("cr3=");
        console_put_dec(g_reg32_cr3);
        console_puts(" pdi=");
        console_put_dec(variant_page_dir_index(aligned));
        console_puts(" pti=");
        console_put_dec(variant_page_table_index(aligned));
        console_puts(" esp=");
        console_put_dec(g_reg32_esp);
        console_puts(" desc=");
        console_put_dec(g_desc32_code ^ g_desc32_data);
        console_putc('\n');
        return 0;
    }
    if (starts32(line, "map32 ")) {
        uint32_t add_off = (uint32_t)(unsigned char)(line[6] ? line[6] : 0x10);
        add_off <<= 8;
        if (add_off == 0u) {
            add_off = 0x1000u;
        }
        g_reg32_cr3 = variant_page_align(variant_mask32((uint64_t)g_reg32_cr3 + (uint64_t)add_off));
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
