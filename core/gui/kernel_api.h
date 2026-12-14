#ifndef CORE_GUI_KERNEL_API_H
#define CORE_GUI_KERNEL_API_H

#include <stdint.h>
#include "event.h"

#define GUI_SURF_PUT 0ULL
#define GUI_SURF_FILL 1ULL
#define GUI_SURF_GET 2ULL
#define GUI_SURF_DAMAGE 3ULL

void gui_kernel_api_init(void);
int gui_surface_put_checked(uint64_t x, uint64_t y, uint32_t color);
uint32_t gui_surface_get_checked(uint64_t x, uint64_t y);
int gui_surface_fill_checked(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint32_t color);
int gui_surface_damage_checked(uint64_t x, uint64_t y, uint64_t w, uint64_t h);
int gui_surface_size_checked(uint64_t *width, uint64_t *height);
int64_t gui_syscall_event(uint64_t op, uint64_t arg0, uint64_t arg1, uint64_t arg2);
int64_t gui_syscall_surface(uint64_t op, uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint64_t color);
void gui_kernel_idle_step(void);
void gui_kernel_input_drain(void);

#endif
