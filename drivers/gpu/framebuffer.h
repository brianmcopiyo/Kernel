#ifndef DRIVERS_GPU_FRAMEBUFFER_H
#define DRIVERS_GPU_FRAMEBUFFER_H

#include <stddef.h>
#include <stdint.h>
#include "../../boot/limine.h"

struct framebuffer_info {
    uint32_t *address;
    uint64_t width;
    uint64_t height;
    uint64_t pitch;
    uint16_t bpp;
    uint8_t red_shift;
    uint8_t green_shift;
    uint8_t blue_shift;
    int ready;
};

int framebuffer_init(const struct limine_framebuffer_response *response);
int framebuffer_bind(uint32_t *address, uint64_t width, uint64_t height, uint64_t pitch, uint16_t bpp, uint8_t red_shift, uint8_t green_shift, uint8_t blue_shift);
struct framebuffer_info __attribute__((no_caller_saved_registers)) framebuffer_get_info(void);
uint32_t framebuffer_pack_rgb(uint8_t red, uint8_t green, uint8_t blue);
void __attribute__((no_caller_saved_registers)) framebuffer_store_packed_rgb(uint8_t red, uint8_t green, uint8_t blue, uint32_t *color);
void __attribute__((no_caller_saved_registers)) framebuffer_put_pixel(uint64_t x, uint64_t y, uint32_t color);
uint32_t __attribute__((no_caller_saved_registers)) framebuffer_get_pixel(uint64_t x, uint64_t y);
void __attribute__((no_caller_saved_registers)) framebuffer_fill_rect(uint64_t x, uint64_t y, uint64_t width, uint64_t height, uint32_t color);
void framebuffer_clear(uint32_t color);
int framebuffer_draw_test_pattern(void);
int framebuffer_surface_valid(uint32_t *address, uint64_t width, uint64_t height, uint64_t pitch, uint16_t bpp);

#endif
