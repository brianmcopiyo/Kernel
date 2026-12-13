#include "gpu.h"
#include "gpu/surface.h"
#include "../boot/requests.h"
#include "../drivers/pci/pci.h"
#include "../drivers/console/console.h"
#include "../drivers/gpu/framebuffer.h"

spinlock_t gpu_lock;
gpu_device_t gpu_table[GPU_MAX_DEVICES];
uint32_t gpu_devices = 0;
uint32_t active_gpu = 0;
int gpu_ready = 0;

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
        gpu_attach_software_framebuffer(gpu);
    }
    if (gpu_devices == 0) {
        gpu_device_t *gpu = alloc_gpu();
        if (gpu != 0) {
            text_copy(gpu->name, sizeof(gpu->name), "primary");
            gpu_attach_software_framebuffer(gpu);
        }
    }
    if (gpu_devices < 2U) {
        gpu_device_t *gpu = alloc_gpu();
        if (gpu != 0) {
            make_name(gpu->name, sizeof(gpu->name), "sw", gpu->index);
            gpu_attach_software_framebuffer(gpu);
        }
    }
    active_gpu = 0;
    gpu_table[0].active = 1;
    gpu_route_console(&gpu_table[0]);
    gpu_ready = 1;
    spinlock_release(&gpu_lock);
}

int gpu_fb_ready(void) {
    return framebuffer_get_info().ready;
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
    if (idx >= gpu_devices || idx >= GPU_MAX_DEVICES) {
        spinlock_release(&gpu_lock);
        return -1;
    }
    if (!gpu_table[idx].has_framebuffer) {
        gpu_attach_software_framebuffer(&gpu_table[idx]);
    }
    if (!gpu_surface_ready(&gpu_table[idx])) {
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
    gpu_route_console(&gpu_table[idx]);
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
    return gpu_render_pattern(idx);
}

int gpu_execute_command(const char *line) {
    return gpu_command_execute(line);
}
