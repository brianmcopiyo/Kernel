#include "surface.h"
#include "../shell.h"
#include "../../drivers/console/console.h"

static int text_equal(const char *a, const char *b) {
    size_t i = 0;
    if (a == 0 || b == 0) {
        return 0;
    }
    while (a[i] && b[i]) {
        if (a[i] != b[i]) {
            return 0;
        }
        i++;
    }
    return a[i] == b[i];
}

static int text_starts(const char *s, const char *p) {
    size_t i = 0;
    if (s == 0 || p == 0) {
        return 0;
    }
    while (p[i]) {
        if (s[i] != p[i]) {
            return 0;
        }
        i++;
    }
    return 1;
}

static uint32_t parse_u32(const char *s) {
    uint32_t v = 0;
    if (s == 0) {
        return 0;
    }
    while (*s == ' ') {
        s++;
    }
    while (*s >= '0' && *s <= '9') {
        v = v * 10U + (uint32_t)(*s - '0');
        s++;
    }
    return v;
}

static void emit_amber(const char *s) {
    if (!shell_is_capturing()) {
        shell_emit_raw_puts("\x1b[38;2;210;153;34m");
    }
    shell_emit_raw_puts(s);
}

static void emit_green(const char *s) {
    if (!shell_is_capturing()) {
        shell_emit_raw_puts("\x1b[38;2;126;231;135m");
    }
    shell_emit_raw_puts(s);
}

static void emit_green_u64(uint64_t v) {
    if (!shell_is_capturing()) {
        shell_emit_raw_puts("\x1b[38;2;126;231;135m");
    }
    shell_emit_raw_put_dec(v);
}

static void emit_green_hex(uint64_t v) {
    static const char hex_chars[] = "0123456789abcdef";
    char buf[19];
    int i;
    if (!shell_is_capturing()) {
        shell_emit_raw_puts("\x1b[38;2;126;231;135m");
    }
    buf[0] = '0';
    buf[1] = 'x';
    for (i = 0; i < 16; i++) {
        buf[2 + i] = hex_chars[(v >> ((15 - i) * 4)) & 0xFULL];
    }
    buf[18] = '\0';
    shell_emit_raw_puts(buf);
}

static void emit_newline(void) {
    shell_emit_raw_putc('\n');
}

static void print_gpu(const gpu_device_t *gpu) {
    emit_amber("gpu ");
    emit_green_u64(gpu->index);
    emit_amber(" name ");
    emit_green(gpu->name);
    emit_amber(" id ");
    emit_green_u64(gpu->virtual_id);
    if (gpu->has_pci) {
        emit_amber(" pci ");
        emit_green_u64(gpu->pci_bus);
        emit_amber(":");
        emit_green_u64(gpu->pci_slot);
        emit_amber(":");
        emit_green_u64(gpu->pci_func);
        emit_amber(" vendor ");
        emit_green_u64(gpu->vendor_id);
        emit_amber(" device ");
        emit_green_u64(gpu->device_id);
    } else {
        emit_amber(" pci ");
        emit_green("virtual");
    }
    emit_amber(" fb ");
    emit_green_hex(gpu->fb_addr);
    emit_amber(" res ");
    emit_green_u64(gpu->width);
    emit_amber("x");
    emit_green_u64(gpu->height);
    emit_amber(" pitch ");
    emit_green_u64(gpu->pitch);
    emit_amber(" bpp ");
    emit_green_u64(gpu->bpp);
    emit_amber(" frames ");
    emit_green_u64(gpu->frames_rendered);
    emit_amber(" active ");
    emit_green(gpu->active ? "yes" : "no");
    emit_newline();
}

static void print_gpu_list(void) {
    uint32_t i;
    for (i = 0; i < gpu_devices; i++) {
        print_gpu(&gpu_table[i]);
    }
}

int gpu_command_execute(const char *line) {
    const gpu_device_t *gpu;
    if (line == 0) {
        return -1;
    }
    while (*line == ' ') {
        line++;
    }
    if (text_equal(line, "gpu") || text_equal(line, "gpu list")) {
        print_gpu_list();
        return 0;
    }
    if (text_equal(line, "gpu info")) {
        gpu = gpu_get_device(active_gpu);
        emit_amber("gpus ");
        emit_green_u64(gpu_devices);
        emit_amber(" active ");
        emit_green_u64(active_gpu);
        if (gpu != 0) {
            emit_amber(" device ");
            emit_green(gpu->name);
            emit_amber(" res ");
            emit_green_u64(gpu->width);
            emit_amber("x");
            emit_green_u64(gpu->height);
            emit_amber(" route ");
            emit_green_u64(active_gpu);
            emit_amber(" frames ");
            emit_green_u64(gpu->frames_rendered);
        }
        emit_newline();
        return 0;
    }
    if (text_starts(line, "gpu select ")) {
        uint32_t idx = parse_u32(line + 11);
        if (gpu_select(idx) != 0) {
            emit_amber("error ");
            emit_green("invalid gpu index");
            emit_newline();
            return -1;
        }
        gpu = gpu_get_device(active_gpu);
        emit_amber("gpu ");
        emit_green_u64(active_gpu);
        emit_amber(" device ");
        emit_green(gpu != 0 ? gpu->name : "");
        emit_amber(" route ");
        emit_green_u64(active_gpu);
        if (gpu != 0) {
            uint64_t cols = 0;
            uint64_t rows = 0;
            emit_amber(" res ");
            emit_green_u64(gpu->width);
            emit_amber("x");
            emit_green_u64(gpu->height);
            console_get_dimensions(&cols, &rows);
            emit_amber(" cols ");
            emit_green_u64(cols);
            emit_amber(" rows ");
            emit_green_u64(rows);
        }
        emit_newline();
        return 0;
    }
    if (text_starts(line, "gpu test ")) {
        uint32_t idx = parse_u32(line + 9);
        if (gpu_render_test_pattern(idx) != 0) {
            emit_amber("error ");
            emit_green("invalid gpu index");
            emit_newline();
            return -1;
        }
        gpu = gpu_get_device(idx);
        emit_amber("rendered gpu ");
        emit_green_u64(idx);
        emit_amber(" device ");
        emit_green(gpu != 0 ? gpu->name : "");
        emit_amber(" frames ");
        emit_green_u64(gpu != 0 ? gpu->frames_rendered : 0);
        emit_newline();
        return 0;
    }
    return -1;
}
