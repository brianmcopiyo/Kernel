#ifndef CORE_GPU_SURFACE_H
#define CORE_GPU_SURFACE_H

#include "../gpu.h"
#include "../smp.h"

extern spinlock_t gpu_lock;
extern gpu_device_t gpu_table[GPU_MAX_DEVICES];
extern uint32_t gpu_devices;
extern uint32_t active_gpu;
extern int gpu_ready;

int gpu_surface_ready(const gpu_device_t *gpu);
void gpu_route_console(const gpu_device_t *gpu);
void gpu_attach_software_framebuffer(gpu_device_t *gpu);
int gpu_render_pattern(uint32_t idx);
int gpu_command_execute(const char *line);

#endif
