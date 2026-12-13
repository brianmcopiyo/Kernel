#ifndef ARCH_32BIT_VIDEO_INTERNAL_H
#define ARCH_32BIT_VIDEO_INTERNAL_H

#include "../video.h"
#include "../priv.h"
#include "../ipc.h"
#include "../../../drivers/gpu/framebuffer.h"

extern struct fb32_surface fb32_surf;
extern struct gpu32_state gpu32_st;
extern struct type32_metrics type32_m;
extern uint32_t fb32_last_status;
extern const uint8_t fb32_glyph_A[FB32_GLYPH_ROWS];

uint32_t fb32_bpp_for(uint32_t format);
int fb32_priv_ok(void);
int fb32_in_clip(uint32_t x, uint32_t y, uint32_t w, uint32_t h);
void type32_recompute(void);

#endif
