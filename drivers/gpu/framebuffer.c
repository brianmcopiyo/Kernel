#include "framebuffer.h"

static struct framebuffer_info active_fb;

int framebuffer_init(const struct limine_framebuffer_response *response) {
    if (response == NULL || response->framebuffer_count == 0 || response->framebuffers[0] == NULL) {
        active_fb.ready = 0;
        return -1;
    }

    const struct limine_framebuffer *fb = response->framebuffers[0];
    active_fb.address = (uint32_t *)fb->address;
    active_fb.width = fb->width;
    active_fb.height = fb->height;
    active_fb.pitch = fb->pitch;
    active_fb.bpp = fb->bpp;
    active_fb.red_shift = fb->red_mask_shift;
    active_fb.green_shift = fb->green_mask_shift;
    active_fb.blue_shift = fb->blue_mask_shift;
    active_fb.ready = (active_fb.address != NULL && active_fb.bpp == 32) ? 1 : 0;

    return active_fb.ready ? 0 : -1;
}

int framebuffer_surface_valid(uint32_t *address, uint64_t width, uint64_t height, uint64_t pitch, uint16_t bpp) {
    if (address == NULL || width == 0 || height == 0 || bpp != 32) {
        return 0;
    }
    if (width > (~0ULL / 4ULL) || pitch < width * 4ULL) {
        return 0;
    }
    if (width > 8192ULL || height > 8192ULL) {
        return 0;
    }
    if ((pitch & 3ULL) != 0) {
        return 0;
    }
    if (height > (~0ULL / pitch)) {
        return 0;
    }
    return 1;
}

int framebuffer_bind(uint32_t *address, uint64_t width, uint64_t height, uint64_t pitch, uint16_t bpp, uint8_t red_shift, uint8_t green_shift, uint8_t blue_shift) {
    if (!framebuffer_surface_valid(address, width, height, pitch, bpp)) {
        return -1;
    }
    active_fb.address = address;
    active_fb.width = width;
    active_fb.height = height;
    active_fb.pitch = pitch;
    active_fb.bpp = bpp;
    active_fb.red_shift = red_shift;
    active_fb.green_shift = green_shift;
    active_fb.blue_shift = blue_shift;
    active_fb.ready = 1;
    return 0;
}

struct framebuffer_info __attribute__((no_caller_saved_registers)) framebuffer_get_info(void) {
    return active_fb;
}

void __attribute__((no_caller_saved_registers)) framebuffer_store_packed_rgb(uint8_t red, uint8_t green, uint8_t blue, uint32_t *color) {
    if (color != 0) {
        *color = ((uint32_t)red << active_fb.red_shift) |
                 ((uint32_t)green << active_fb.green_shift) |
                 ((uint32_t)blue << active_fb.blue_shift);
    }
}

uint32_t framebuffer_pack_rgb(uint8_t red, uint8_t green, uint8_t blue) {
    uint32_t color = 0;
    framebuffer_store_packed_rgb(red, green, blue, &color);
    return color;
}

void __attribute__((no_caller_saved_registers)) framebuffer_put_pixel(uint64_t x, uint64_t y, uint32_t color) {
    if (!active_fb.ready || x >= active_fb.width || y >= active_fb.height) {
        return;
    }

    uint8_t *row = (uint8_t *)active_fb.address + (y * active_fb.pitch);
    uint32_t *pixel = (uint32_t *)(row + (x * sizeof(uint32_t)));
    *pixel = color;
}

uint32_t __attribute__((no_caller_saved_registers)) framebuffer_get_pixel(uint64_t x, uint64_t y) {
    if (!active_fb.ready || x >= active_fb.width || y >= active_fb.height) {
        return 0U;
    }
    {
        uint8_t *row = (uint8_t *)active_fb.address + (y * active_fb.pitch);
        uint32_t *pixel = (uint32_t *)(row + (x * sizeof(uint32_t)));
        return *pixel;
    }
}

void __attribute__((no_caller_saved_registers)) framebuffer_fill_rect(uint64_t x, uint64_t y, uint64_t width, uint64_t height, uint32_t color) {
    if (!active_fb.ready || x >= active_fb.width || y >= active_fb.height) {
        return;
    }

    uint64_t max_x;
    uint64_t max_y;
    if (width != 0ULL && x > (~0ULL - width)) {
        max_x = ~0ULL;
    } else {
        max_x = x + width;
    }
    if (height != 0ULL && y > (~0ULL - height)) {
        max_y = ~0ULL;
    } else {
        max_y = y + height;
    }
    if (max_x > active_fb.width) {
        max_x = active_fb.width;
    }
    if (max_y > active_fb.height) {
        max_y = active_fb.height;
    }

    for (uint64_t py = y; py < max_y; py++) {
        for (uint64_t px = x; px < max_x; px++) {
            framebuffer_put_pixel(px, py, color);
        }
    }
}

void framebuffer_clear(uint32_t color) {
    framebuffer_fill_rect(0, 0, active_fb.width, active_fb.height, color);
}

int framebuffer_draw_test_pattern(void) {
    uint64_t band;
    uint64_t x;
    uint64_t y;
    if (!active_fb.ready || active_fb.width == 0 || active_fb.height == 0) {
        return -1;
    }
    framebuffer_clear(framebuffer_pack_rgb(16, 16, 24));
    band = active_fb.width / 4;
    if (band == 0) {
        band = 1;
    }
    framebuffer_fill_rect(0, 0, band, active_fb.height, framebuffer_pack_rgb(210, 153, 34));
    framebuffer_fill_rect(band, 0, band, active_fb.height, framebuffer_pack_rgb(126, 231, 135));
    framebuffer_fill_rect(band * 2, 0, band, active_fb.height, framebuffer_pack_rgb(121, 192, 255));
    if (band * 3 < active_fb.width) {
        framebuffer_fill_rect(band * 3, 0, active_fb.width - (band * 3), active_fb.height, framebuffer_pack_rgb(230, 237, 243));
    }
    for (x = 0; x < active_fb.width; x++) {
        framebuffer_put_pixel(x, 0, framebuffer_pack_rgb(255, 255, 255));
        framebuffer_put_pixel(x, active_fb.height - 1, framebuffer_pack_rgb(255, 255, 255));
    }
    for (y = 0; y < active_fb.height; y++) {
        framebuffer_put_pixel(0, y, framebuffer_pack_rgb(255, 255, 255));
        framebuffer_put_pixel(active_fb.width - 1, y, framebuffer_pack_rgb(255, 255, 255));
    }
    return 0;
}
