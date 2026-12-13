#include "video.h"
#include "priv.h"
#include "ipc.h"

static struct fb32_surface fb32_surf;
static struct gpu32_state gpu32_st;
static uint32_t fb32_last_status = FB32_STATUS_OK;

static uint32_t fb32_bpp_for(uint32_t format) {
    if (format == FB32_FMT_RGB332) {
        return 8U;
    }
    if (format == FB32_FMT_RGB565) {
        return 16U;
    }
    if (format == FB32_FMT_XRGB8888) {
        return 32U;
    }
    return 0U;
}

static int fb32_priv_ok(void) {
    if (priv32_is_user()) {
        fb32_last_status = FB32_STATUS_DENIED;
        return 0;
    }
    return 1;
}

static int fb32_in_clip(uint32_t x, uint32_t y, uint32_t w, uint32_t h) {
    if (w == 0U || h == 0U) {
        return 0;
    }
    if (x < fb32_surf.clip_x0 || y < fb32_surf.clip_y0) {
        return 0;
    }
    if (x + w < x || y + h < y) {
        return 0;
    }
    if (x + w > fb32_surf.clip_x1 || y + h > fb32_surf.clip_y1) {
        return 0;
    }
    return 1;
}

void fb32_init(void) {
    fb32_surf.width = 320U;
    fb32_surf.height = 200U;
    fb32_surf.format = FB32_FMT_XRGB8888;
    fb32_surf.bpp = 32U;
    fb32_surf.pitch = fb32_surf.width * (fb32_surf.bpp / 8U);
    fb32_surf.clip_x0 = 0U;
    fb32_surf.clip_y0 = 0U;
    fb32_surf.clip_x1 = fb32_surf.width;
    fb32_surf.clip_y1 = fb32_surf.height;
    fb32_surf.clears = 0U;
    fb32_surf.fills = 0U;
    fb32_surf.blits = 0U;
    fb32_surf.faults = 0U;
    fb32_last_status = FB32_STATUS_OK;
    gpu32_init();
}

void gpu32_init(void) {
    gpu32_st.active = 1U;
    gpu32_st.commands = 0U;
    gpu32_st.cursor_row = 0U;
    gpu32_st.cursor_col = 0U;
    gpu32_st.scroll = 0U;
    gpu32_st.color = 0x00FFFFFFU;
}

uint32_t fb32_width(void) {
    return fb32_surf.width;
}

uint32_t fb32_height(void) {
    return fb32_surf.height;
}

uint32_t fb32_pitch(void) {
    return fb32_surf.pitch;
}

uint32_t fb32_format(void) {
    return fb32_surf.format;
}

uint32_t fb32_bpp(void) {
    return fb32_surf.bpp;
}

uint32_t fb32_status(void) {
    return fb32_last_status;
}

uint32_t fb32_clears(void) {
    return fb32_surf.clears;
}

uint32_t fb32_fills(void) {
    return fb32_surf.fills;
}

uint32_t fb32_blits(void) {
    return fb32_surf.blits;
}

uint32_t fb32_faults(void) {
    return fb32_surf.faults;
}

int fb32_set_mode(uint32_t width, uint32_t height, uint32_t format) {
    uint32_t bpp;
    if (!fb32_priv_ok()) {
        return -1;
    }
    bpp = fb32_bpp_for(format);
    if (bpp == 0U) {
        fb32_last_status = FB32_STATUS_BADFMT;
        fb32_surf.faults = fb32_surf.faults + 1U;
        return -1;
    }
    if (width == 0U || height == 0U || width > FB32_MAX_WIDTH || height > FB32_MAX_HEIGHT) {
        fb32_last_status = FB32_STATUS_RANGE;
        fb32_surf.faults = fb32_surf.faults + 1U;
        return -1;
    }
    fb32_surf.width = width;
    fb32_surf.height = height;
    fb32_surf.format = format;
    fb32_surf.bpp = bpp;
    fb32_surf.pitch = width * (bpp / 8U);
    fb32_surf.clip_x0 = 0U;
    fb32_surf.clip_y0 = 0U;
    fb32_surf.clip_x1 = width;
    fb32_surf.clip_y1 = height;
    fb32_last_status = FB32_STATUS_OK;
    (void)gpu32_note_command();
    return 0;
}

int fb32_set_clip(uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1) {
    if (!fb32_priv_ok()) {
        return -1;
    }
    if (x1 <= x0 || y1 <= y0 || x1 > fb32_surf.width || y1 > fb32_surf.height) {
        fb32_last_status = FB32_STATUS_CLIP;
        fb32_surf.faults = fb32_surf.faults + 1U;
        return -1;
    }
    fb32_surf.clip_x0 = x0;
    fb32_surf.clip_y0 = y0;
    fb32_surf.clip_x1 = x1;
    fb32_surf.clip_y1 = y1;
    fb32_last_status = FB32_STATUS_OK;
    return 0;
}

int fb32_clear(uint32_t color) {
    if (!fb32_priv_ok()) {
        return -1;
    }
    (void)color;
    fb32_surf.clears = fb32_surf.clears + 1U;
    fb32_last_status = FB32_STATUS_OK;
    (void)gpu32_note_command();
    return 0;
}

int fb32_fill(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t color) {
    if (!fb32_priv_ok()) {
        return -1;
    }
    if (!fb32_in_clip(x, y, w, h)) {
        fb32_last_status = FB32_STATUS_CLIP;
        fb32_surf.faults = fb32_surf.faults + 1U;
        return -1;
    }
    (void)color;
    fb32_surf.fills = fb32_surf.fills + 1U;
    fb32_last_status = FB32_STATUS_OK;
    (void)gpu32_note_command();
    return 0;
}

int fb32_blit(uint32_t dx, uint32_t dy, uint32_t sx, uint32_t sy, uint32_t w, uint32_t h) {
    if (!fb32_priv_ok()) {
        return -1;
    }
    if (!fb32_in_clip(dx, dy, w, h) || !fb32_in_clip(sx, sy, w, h)) {
        fb32_last_status = FB32_STATUS_CLIP;
        fb32_surf.faults = fb32_surf.faults + 1U;
        return -1;
    }
    fb32_surf.blits = fb32_surf.blits + 1U;
    fb32_last_status = FB32_STATUS_OK;
    (void)gpu32_note_command();
    return 0;
}

const struct fb32_surface *fb32_get(void) {
    return &fb32_surf;
}

uint32_t gpu32_active(void) {
    return gpu32_st.active;
}

uint32_t gpu32_commands(void) {
    return gpu32_st.commands;
}

uint32_t gpu32_cursor_row(void) {
    return gpu32_st.cursor_row;
}

uint32_t gpu32_cursor_col(void) {
    return gpu32_st.cursor_col;
}

uint32_t gpu32_scroll(void) {
    return gpu32_st.scroll;
}

uint32_t gpu32_color(void) {
    return gpu32_st.color;
}

int gpu32_set_cursor(uint32_t row, uint32_t col) {
    if (!fb32_priv_ok()) {
        return -1;
    }
    if (row >= 50U || col >= 160U) {
        fb32_last_status = FB32_STATUS_RANGE;
        return -1;
    }
    gpu32_st.cursor_row = row;
    gpu32_st.cursor_col = col;
    if (row > 24U) {
        gpu32_st.scroll = gpu32_st.scroll + 1U;
    }
    fb32_last_status = FB32_STATUS_OK;
    return 0;
}

int gpu32_set_color(uint32_t color) {
    if (!fb32_priv_ok()) {
        return -1;
    }
    gpu32_st.color = color;
    fb32_last_status = FB32_STATUS_OK;
    return 0;
}

int gpu32_note_command(void) {
    gpu32_st.commands = gpu32_st.commands + 1U;
    return 0;
}

const struct gpu32_state *gpu32_get(void) {
    return &gpu32_st;
}

int fb32_self_test(void) {
    fb32_init();
    priv32_enter_kernel();
    if (fb32_set_mode(640U, 480U, FB32_FMT_XRGB8888) != 0 || fb32_pitch() != 2560U) {
        return -1;
    }
    if (fb32_set_clip(10U, 10U, 100U, 100U) != 0) {
        return -1;
    }
    if (fb32_fill(10U, 10U, 20U, 20U, 0xFF00FFU) != 0 || fb32_fills() == 0U) {
        return -1;
    }
    if (fb32_fill(0U, 0U, 5U, 5U, 0U) == 0) {
        return -1;
    }
    if (fb32_blit(20U, 20U, 30U, 30U, 8U, 8U) != 0 || fb32_blits() == 0U) {
        return -1;
    }
    if (gpu32_set_cursor(1U, 2U) != 0 || gpu32_commands() == 0U) {
        return -1;
    }
    if (drv32_count() > DRV32_SLOT_CAP) {
        return -1;
    }
    return 0;
}
