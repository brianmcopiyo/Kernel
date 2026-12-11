#include "gpu.h"
#include "shell.h"
#include "smp.h"
#include "../boot/requests.h"
#include "../drivers/pci/pci.h"
#include "../drivers/gpu/framebuffer.h"
#include "../drivers/console/console.h"
#include "../mm/pmm.h"
#include "../mm/vmm.h"

#define GPU_SOFT_WIDTH GPU_SW_WIDTH
#define GPU_SOFT_HEIGHT GPU_SW_HEIGHT
#define GPU_SOFT_PITCH GPU_SW_PITCH

static spinlock_t gpu_lock;
static gpu_device_t gpu_table[GPU_MAX_DEVICES];
static uint32_t gpu_devices = 0;
static uint32_t active_gpu = 0;
static int gpu_ready = 0;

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

static void text_copy(char *dst, size_t cap, const char *src) {
    size_t i = 0;
    if (dst == 0 || cap == 0) {
        return;
    }
    if (src != 0) {
        while (i + 1 < cap && src[i]) {
            dst[i] = src[i];
            i++;
        }
    }
    dst[i] = '\0';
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

static void make_name(char *dst, size_t cap, const char *prefix, uint32_t value) {
    char tmp[12];
    size_t n = 0;
    size_t i = 0;
    uint32_t v = value;
    text_copy(dst, cap, prefix);
    if (v == 0) {
        tmp[n++] = '0';
    } else {
        while (v > 0 && n < sizeof(tmp)) {
            tmp[n++] = (char)('0' + (v % 10U));
            v /= 10U;
        }
    }
    while (dst[i]) {
        i++;
    }
    while (n > 0 && i + 1 < cap) {
        dst[i++] = tmp[--n];
    }
    dst[i] = '\0';
}

static gpu_device_t *alloc_gpu(void) {
    gpu_device_t *dev;
    if (gpu_devices >= GPU_MAX_DEVICES) {
        return 0;
    }
    dev = &gpu_table[gpu_devices];
    dev->index = gpu_devices;
    dev->name[0] = '\0';
    dev->width = 0;
    dev->height = 0;
    dev->pitch = 0;
    dev->bpp = 0;
    dev->fb_addr = 0;
    dev->virtual_id = gpu_devices;
    dev->pci_bus = 0;
    dev->pci_slot = 0;
    dev->pci_func = 0;
    dev->vendor_id = 0;
    dev->device_id = 0;
    dev->has_pci = 0;
    dev->has_framebuffer = 0;
    dev->active = 0;
    dev->red_shift = 16;
    dev->green_shift = 8;
    dev->blue_shift = 0;
    dev->frames_rendered = 0;
    dev->software_framebuffer = 0;
    dev->saved_col = 0;
    dev->saved_row = 0;
    dev->cursor_saved = 0;
    gpu_devices++;
    return dev;
}

static int pci_already_used(uint8_t bus, uint8_t slot, uint8_t func) {
    uint32_t i;
    for (i = 0; i < gpu_devices; i++) {
        if (gpu_table[i].has_pci && gpu_table[i].pci_bus == bus &&
            gpu_table[i].pci_slot == slot && gpu_table[i].pci_func == func) {
            return 1;
        }
    }
    return 0;
}

static const struct pci_device *next_display_device(size_t *cursor) {
    size_t count = pci_get_device_count();
    while (*cursor < count) {
        const struct pci_device *dev = pci_get_device(*cursor);
        (*cursor)++;
        if (dev != 0 && dev->class_code == 0x03U) {
            return dev;
        }
    }
    return 0;
}

static void attach_pci(gpu_device_t *gpu, const struct pci_device *pci) {
    if (gpu == 0 || pci == 0) {
        return;
    }
    gpu->has_pci = 1;
    gpu->pci_bus = pci->bus;
    gpu->pci_slot = pci->slot;
    gpu->pci_func = pci->func;
    gpu->vendor_id = pci->vendor_id;
    gpu->device_id = pci->device_id;
    gpu->virtual_id = ((uint32_t)pci->bus << 16) | ((uint32_t)pci->slot << 8) | pci->func;
}

static int surface_ready(const gpu_device_t *gpu) {
    if (gpu == 0 || !gpu->has_framebuffer || gpu->fb_addr == 0) {
        return 0;
    }
    if (!framebuffer_surface_valid((uint32_t *)(uintptr_t)gpu->fb_addr, gpu->width, gpu->height, gpu->pitch, gpu->bpp)) {
        return 0;
    }
    if (gpu->software_framebuffer) {
        if (gpu->width != GPU_SOFT_WIDTH || gpu->height != GPU_SOFT_HEIGHT || gpu->pitch < GPU_SOFT_PITCH) {
            return 0;
        }
    }
    return 1;
}

static void route_console(const gpu_device_t *gpu) {
    if (!surface_ready(gpu)) {
        return;
    }
    if (framebuffer_bind((uint32_t *)(uintptr_t)gpu->fb_addr,
                         gpu->width,
                         gpu->height,
                         gpu->pitch,
                         gpu->bpp,
                         gpu->red_shift,
                         gpu->green_shift,
                         gpu->blue_shift) == 0) {
        console_route_display();
    }
}

static void attach_software_framebuffer(gpu_device_t *gpu) {
    uint64_t bytes;
    uint64_t pages;
    void *phys;
    uint32_t *virt;
    uint64_t i;
    if (gpu == 0 || gpu->has_framebuffer) {
        return;
    }
    bytes = (uint64_t)GPU_SOFT_PITCH * (uint64_t)GPU_SOFT_HEIGHT;
    pages = (bytes + 4095ULL) / 4096ULL;
    phys = pmm_alloc_pages((size_t)pages);
    if (phys == 0) {
        return;
    }
    virt = (uint32_t *)vmm_phys_to_virt((uint64_t)(uintptr_t)phys);
    if (virt == 0) {
        pmm_free_pages(phys, (size_t)pages);
        return;
    }
    for (i = 0; i < bytes / 4ULL; i++) {
        virt[i] = 0;
    }
    gpu->width = GPU_SOFT_WIDTH;
    gpu->height = GPU_SOFT_HEIGHT;
    gpu->pitch = GPU_SOFT_PITCH;
    gpu->bpp = 32;
    gpu->fb_addr = (uint64_t)(uintptr_t)virt;
    gpu->has_framebuffer = 1;
    gpu->software_framebuffer = 1;
    gpu->red_shift = 16;
    gpu->green_shift = 8;
    gpu->blue_shift = 0;
}

void gpu_init(void) {
    struct limine_framebuffer_response *response;
    size_t pci_cursor = 0;
    uint64_t i;
    const struct pci_device *pci;
    if (gpu_ready) {
        return;
    }
    spinlock_init(&gpu_lock);
    spinlock_acquire(&gpu_lock);
    gpu_devices = 0;
    active_gpu = 0;
    response = framebuffer_request.response;
    if (response != 0 && response->framebuffers != 0) {
        for (i = 0; i < response->framebuffer_count; i++) {
            const struct limine_framebuffer *fb = response->framebuffers[i];
            gpu_device_t *gpu;
            if (fb == 0) {
                continue;
            }
            gpu = alloc_gpu();
            if (gpu == 0) {
                break;
            }
            make_name(gpu->name, sizeof(gpu->name), "fb", gpu->index);
            gpu->width = (uint32_t)fb->width;
            gpu->height = (uint32_t)fb->height;
            gpu->pitch = (uint32_t)fb->pitch;
            gpu->bpp = fb->bpp;
            gpu->fb_addr = (uint64_t)(uintptr_t)fb->address;
            gpu->has_framebuffer = (fb->address != 0 && fb->bpp == 32) ? 1 : 0;
            gpu->red_shift = fb->red_mask_shift;
            gpu->green_shift = fb->green_mask_shift;
            gpu->blue_shift = fb->blue_mask_shift;
            pci = next_display_device(&pci_cursor);
            if (pci != 0) {
                attach_pci(gpu, pci);
            }
        }
    }
    for (;;) {
        gpu_device_t *gpu;
        pci = next_display_device(&pci_cursor);
        if (pci == 0) {
            break;
        }
        if (pci_already_used(pci->bus, pci->slot, pci->func)) {
            continue;
        }
        gpu = alloc_gpu();
        if (gpu == 0) {
            break;
        }
        make_name(gpu->name, sizeof(gpu->name), "pci", gpu->index);
        gpu->fb_addr = (uint64_t)(pci->bar[0] & 0xFFFFFFF0U);
        gpu->width = 0;
        gpu->height = 0;
        gpu->pitch = 0;
        gpu->bpp = 0;
        attach_pci(gpu, pci);
        attach_software_framebuffer(gpu);
    }
    if (gpu_devices == 0) {
        gpu_device_t *gpu = alloc_gpu();
        if (gpu != 0) {
            text_copy(gpu->name, sizeof(gpu->name), "primary");
        }
    }
    active_gpu = 0;
    gpu_table[0].active = 1;
    route_console(&gpu_table[0]);
    gpu_ready = 1;
    spinlock_release(&gpu_lock);
}

uint32_t gpu_count(void) {
    uint32_t n;
    spinlock_acquire(&gpu_lock);
    n = gpu_devices;
    spinlock_release(&gpu_lock);
    return n;
}

uint32_t gpu_active_index(void) {
    uint32_t idx;
    spinlock_acquire(&gpu_lock);
    idx = active_gpu;
    spinlock_release(&gpu_lock);
    return idx;
}

const gpu_device_t *gpu_get_device(uint32_t idx) {
    const gpu_device_t *gpu;
    spinlock_acquire(&gpu_lock);
    gpu = (idx < gpu_devices) ? &gpu_table[idx] : 0;
    spinlock_release(&gpu_lock);
    return gpu;
}

int gpu_select(uint32_t idx) {
    uint32_t i;
    uint64_t col = 0;
    uint64_t row = 0;
    spinlock_acquire(&gpu_lock);
    if (idx >= gpu_devices) {
        spinlock_release(&gpu_lock);
        return -1;
    }
    if (!gpu_table[idx].has_framebuffer) {
        attach_software_framebuffer(&gpu_table[idx]);
    }
    if (!surface_ready(&gpu_table[idx])) {
        spinlock_release(&gpu_lock);
        return -1;
    }
    console_save_cursor(&col, &row);
    if (active_gpu < gpu_devices) {
        gpu_table[active_gpu].saved_col = col;
        gpu_table[active_gpu].saved_row = row;
        gpu_table[active_gpu].cursor_saved = 1;
    }
    for (i = 0; i < gpu_devices; i++) {
        gpu_table[i].active = (i == idx) ? 1 : 0;
    }
    active_gpu = idx;
    route_console(&gpu_table[idx]);
    console_refresh_display();
    if (gpu_table[idx].cursor_saved) {
        console_restore_cursor(gpu_table[idx].saved_col, gpu_table[idx].saved_row);
    } else {
        console_restore_cursor(0, 0);
        gpu_table[idx].saved_col = 0;
        gpu_table[idx].saved_row = 0;
        gpu_table[idx].cursor_saved = 1;
    }
    console_refresh_display();
    if (gpu_table[idx].cursor_saved) {
        console_restore_cursor(gpu_table[idx].saved_col, gpu_table[idx].saved_row);
    }
    spinlock_release(&gpu_lock);
    return 0;
}

int gpu_render_test_pattern(uint32_t idx) {
    struct framebuffer_info saved;
    gpu_device_t *gpu;
    uint64_t col = 0;
    uint64_t row = 0;
    spinlock_acquire(&gpu_lock);
    if (idx >= gpu_devices) {
        spinlock_release(&gpu_lock);
        return -1;
    }
    gpu = &gpu_table[idx];
    if (!gpu->has_framebuffer) {
        attach_software_framebuffer(gpu);
    }
    if (!surface_ready(gpu)) {
        spinlock_release(&gpu_lock);
        return -1;
    }
    console_save_cursor(&col, &row);
    if (active_gpu < gpu_devices) {
        gpu_table[active_gpu].saved_col = col;
        gpu_table[active_gpu].saved_row = row;
        gpu_table[active_gpu].cursor_saved = 1;
    }
    saved = framebuffer_get_info();
    if (framebuffer_bind((uint32_t *)(uintptr_t)gpu->fb_addr,
                         gpu->width,
                         gpu->height,
                         gpu->pitch,
                         gpu->bpp,
                         gpu->red_shift,
                         gpu->green_shift,
                         gpu->blue_shift) != 0) {
        spinlock_release(&gpu_lock);
        return -1;
    }
    if (framebuffer_draw_test_pattern() != 0) {
        if (active_gpu < gpu_devices && surface_ready(&gpu_table[active_gpu])) {
            route_console(&gpu_table[active_gpu]);
        } else if (saved.ready) {
            framebuffer_bind(saved.address, saved.width, saved.height, saved.pitch, saved.bpp,
                             saved.red_shift, saved.green_shift, saved.blue_shift);
        }
        console_refresh_display();
        console_restore_cursor(col, row);
        spinlock_release(&gpu_lock);
        return -1;
    }
    gpu->frames_rendered++;
    if (active_gpu < gpu_devices && surface_ready(&gpu_table[active_gpu])) {
        route_console(&gpu_table[active_gpu]);
    } else if (saved.ready) {
        framebuffer_bind(saved.address, saved.width, saved.height, saved.pitch, saved.bpp,
                         saved.red_shift, saved.green_shift, saved.blue_shift);
    }
    console_refresh_display();
    console_restore_cursor(col, row);
    if (active_gpu < gpu_devices) {
        gpu_table[active_gpu].saved_col = col;
        gpu_table[active_gpu].saved_row = row;
        gpu_table[active_gpu].cursor_saved = 1;
    }
    spinlock_release(&gpu_lock);
    return 0;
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

int gpu_execute_command(const char *line) {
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
