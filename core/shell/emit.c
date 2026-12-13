#include "internal.h"

const char *color_role_seq(enum shell_color_role role) {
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

void shell_set_color_role(enum shell_color_role role) {
    active_color_role = role;
    if (!capture_active && !plain_output) {
        console_puts(color_role_seq(role));
    }
}

void shell_reset_color_role(void) {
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

void shell_emit_putc(char c) {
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

void shell_emit_puts(const char *s) {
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

void shell_emit_put_dec(uint64_t val) {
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

void shell_emit_put_hex16(uint16_t val) {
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

void shell_emit_flag_puts(const char *s) {
    shell_set_color_role(COLOR_FLAG);
    shell_emit_puts(s);
    shell_set_color_role(COLOR_DATA);
}

void shell_emit_flag_putc(char c) {
    shell_set_color_role(COLOR_FLAG);
    shell_emit_putc(c);
    shell_set_color_role(COLOR_DATA);
}

void shell_emit_flag_dec(uint64_t val) {
    shell_set_color_role(COLOR_FLAG);
    shell_emit_put_dec(val);
    shell_set_color_role(COLOR_DATA);
}

void shell_emit_put_hex64(uint64_t value) {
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

void shell_emit_variant_identity(void) {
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
