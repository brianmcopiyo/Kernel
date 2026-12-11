#include "surface.h"
#include "../../drivers/gpu/framebuffer.h"
#include "../../drivers/console/console.h"
#include "../../mm/pmm.h"
#include "../../mm/vmm.h"

int gpu_surface_ready(const gpu_device_t *gpu) {
    if (gpu == 0 || !gpu->has_framebuffer || gpu->fb_addr == 0) {
        return 0;
    }
    if (!framebuffer_surface_valid((uint32_t *)(uintptr_t)gpu->fb_addr, gpu->width, gpu->height, gpu->pitch, gpu->bpp)) {
        return 0;
    }
    if (gpu->software_framebuffer) {
        if (gpu->width != GPU_SW_WIDTH || gpu->height != GPU_SW_HEIGHT || gpu->pitch < GPU_SW_PITCH) {
            return 0;
        }
    }
    return 1;
}

void gpu_route_console(const gpu_device_t *gpu) {
    if (!gpu_surface_ready(gpu)) {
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

void gpu_attach_software_framebuffer(gpu_device_t *gpu) {
    uint64_t bytes;
    uint64_t pages;
    void *phys;
    uint32_t *virt;
    uint64_t i;
    if (gpu == 0 || gpu->has_framebuffer) {
        return;
    }
    bytes = (uint64_t)GPU_SW_PITCH * (uint64_t)GPU_SW_HEIGHT;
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
    gpu->width = GPU_SW_WIDTH;
    gpu->height = GPU_SW_HEIGHT;
    gpu->pitch = GPU_SW_PITCH;
    gpu->bpp = 32;
    gpu->fb_addr = (uint64_t)(uintptr_t)virt;
    gpu->has_framebuffer = 1;
    gpu->software_framebuffer = 1;
    gpu->red_shift = 16;
    gpu->green_shift = 8;
    gpu->blue_shift = 0;
}

int gpu_render_pattern(uint32_t idx) {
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
        gpu_attach_software_framebuffer(gpu);
    }
    if (!gpu_surface_ready(gpu)) {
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
        if (active_gpu < gpu_devices && gpu_surface_ready(&gpu_table[active_gpu])) {
            gpu_route_console(&gpu_table[active_gpu]);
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
    if (active_gpu < gpu_devices && gpu_surface_ready(&gpu_table[active_gpu])) {
        gpu_route_console(&gpu_table[active_gpu]);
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
