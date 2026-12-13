#ifndef CORE_GPU_H
#define CORE_GPU_H

#include <stddef.h>
#include <stdint.h>

#define GPU_MAX_DEVICES 8
#define GPU_MAX_NAME 32
#define GPU_SW_WIDTH 320
#define GPU_SW_HEIGHT 200
#define GPU_SW_BPP 32
#define GPU_SW_PITCH (GPU_SW_WIDTH * (GPU_SW_BPP / 8))

typedef struct {
    uint32_t index;
    char name[GPU_MAX_NAME];
    uint32_t width;
    uint32_t height;
    uint32_t pitch;
    uint16_t bpp;
    uint64_t fb_addr;
    uint32_t virtual_id;
    uint8_t pci_bus;
    uint8_t pci_slot;
    uint8_t pci_func;
    uint16_t vendor_id;
    uint16_t device_id;
    int has_pci;
    int has_framebuffer;
    int active;
    uint8_t red_shift;
    uint8_t green_shift;
    uint8_t blue_shift;
    uint64_t frames_rendered;
    int software_framebuffer;
    uint64_t saved_col;
    uint64_t saved_row;
    int cursor_saved;
} gpu_device_t;

void gpu_init(void);
uint32_t gpu_count(void);
uint32_t gpu_active_index(void);
const gpu_device_t *gpu_get_device(uint32_t idx);
int gpu_fb_ready(void);
int gpu_select(uint32_t idx);
int gpu_render_test_pattern(uint32_t idx);
int gpu_execute_command(const char *line);

#endif
