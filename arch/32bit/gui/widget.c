#include "internal.h"

int ui32_button(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t state) {
    uint32_t fill;
    if (!priv_ok()) {
        return -1;
    }
    if (state == UI32_BTN_DISABLED) {
        fill = palette.frame;
    } else if (state == UI32_BTN_ACTIVE) {
        fill = palette.active;
    } else if (state == UI32_BTN_HOVER) {
        fill = palette.hover;
    } else if (state == UI32_BTN_FOCUS) {
        fill = palette.accent;
    } else {
        fill = palette.button;
    }
    if (gui32_fill(x, y, w, h, fill) != 0) {
        return -1;
    }
    return gui32_border(x, y, w, h, state == UI32_BTN_FOCUS ? palette.accent : palette.frame);
}

int ui32_label(uint32_t x, uint32_t y) {
    uint32_t adv;
    uint32_t lead;
    uint32_t col;
    uint32_t row;
    if (!priv_ok()) {
        return -1;
    }
    adv = type32_char_adv();
    lead = type32_line_leading();
    if (adv == 0U) {
        adv = 1U;
    }
    if (lead == 0U) {
        lead = 1U;
    }
    col = x / adv;
    row = y / lead;
    return type32_plot_char(col, row, 0);
}

int ui32_divider(uint32_t x, uint32_t y, uint32_t length, uint32_t vertical) {
    if (!priv_ok()) {
        return -1;
    }
    if (length == 0U) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    if (vertical) {
        return gui32_fill(x, y, GUI32_BORDER_PX, length, palette.frame);
    }
    return gui32_fill(x, y, length, GUI32_BORDER_PX, palette.frame);
}

int ui32_scrollbar(uint32_t x, uint32_t y, uint32_t w, uint32_t h, uint32_t orient, uint32_t value, uint32_t maximum) {
    uint32_t track;
    uint32_t thumb;
    uint32_t pos;
    uint32_t prod;
    if (!priv_ok()) {
        return -1;
    }
    if (w < 4U || h < 4U || value > maximum || maximum == 0U) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    if (gui32_fill(x, y, w, h, palette.status) != 0) {
        return -1;
    }
    if (orient == UI32_SCROLL_HORIZ) {
        track = w > 4U ? w - 4U : 1U;
    } else {
        track = h > 4U ? h - 4U : 1U;
    }
    thumb = track / 4U;
    if (thumb == 0U) {
        thumb = 1U;
    }
    if (!variant_mul32_ok(track - thumb, value, &prod)) {
        last_status = GUI32_STATUS_RANGE;
        return -1;
    }
    pos = prod / maximum;
    if (orient == UI32_SCROLL_HORIZ) {
        return gui32_fill(x + 2U + pos, y + 1U, thumb, h > 2U ? h - 2U : 1U, palette.accent);
    }
    return gui32_fill(x + 1U, y + 2U + pos, w > 2U ? w - 2U : 1U, thumb, palette.accent);
}

void desktop32_text(uint32_t x, uint32_t y, const char *text, uint32_t fg, uint32_t bg) {
    uint32_t adv = type32_char_adv();
    if (adv == 0U) {
        adv = 10U;
    }
    if (!text) {
        return;
    }
    while (*text != '\0') {
        font_draw_glyph((uint64_t)x, (uint64_t)y, *text, fg, bg);
        x += adv;
        text++;
    }
}

int gui32_desktop_present(void) {
    struct framebuffer_info fb = framebuffer_get_info();
    uint32_t sw;
    uint32_t sh;
    uint32_t term_w;
    uint32_t term_h;
    uint32_t sys_w;
    uint32_t bg;
    uint32_t panel;
    uint32_t term;
    uint32_t text;
    uint32_t line;
    uint32_t x;
    uint32_t y;
    if (!fb.ready) {
        return -1;
    }
    priv32_enter_kernel();
    gui32_init();
    sw = fb32_width();
    sh = fb32_height();
    if (fb.width > 0ULL && fb.height > 0ULL && fb.width <= (uint64_t)FB32_MAX_WIDTH &&
        fb.height <= (uint64_t)FB32_MAX_HEIGHT) {
        (void)fb32_set_mode((uint32_t)fb.width, (uint32_t)fb.height, FB32_FMT_XRGB8888);
        sw = fb32_width();
        sh = fb32_height();
    }
    (void)fb32_set_clip(0U, 0U, sw, sh);
    bg = 0x000F172AU;
    panel = 0x00111827U;
    term = 0x000B1220U;
    text = 0x00E2E8F0U;
    line = 0x00334155U;
    framebuffer_fill_rect(0ULL, 0ULL, (uint64_t)sw, (uint64_t)sh, bg);
    for (x = 0U; x < sw; x += 32U) {
        framebuffer_fill_rect((uint64_t)x, 0ULL, 1ULL, (uint64_t)sh, 0x001E293BU);
    }
    for (y = 0U; y < sh; y += 32U) {
        framebuffer_fill_rect(0ULL, (uint64_t)y, (uint64_t)sw, 1ULL, 0x001E293BU);
    }
    framebuffer_fill_rect(0ULL, 0ULL, (uint64_t)sw, 28ULL, panel);
    framebuffer_fill_rect(0ULL, 27ULL, (uint64_t)sw, 1ULL, line);
    desktop32_text(10U, 8U, "Kernel 32-bit", text, panel);
    desktop32_text(160U, 8U, "Dark", 0x0038BDF8U, panel);
    term_w = (sw * 2U) / 3U;
    if (term_w + 48U > sw) {
        term_w = sw > 48U ? sw - 48U : sw;
    }
    term_h = sh > 28U + 36U + 48U ? sh - 28U - 36U - 32U : 80U;
    sys_w = sw > term_w + 48U ? sw - term_w - 48U : 80U;
    (void)gui32_set_theme(GUI32_THEME_DARK);
    (void)ui32_window_open(16U, 40U, term_w, term_h);
    (void)ui32_window_open(16U + term_w + 12U, 40U, sys_w, term_h);
    (void)ui32_raise(0U);
    framebuffer_fill_rect(16ULL, 40ULL, (uint64_t)term_w, (uint64_t)term_h, term);
    framebuffer_fill_rect(16ULL, 40ULL, (uint64_t)term_w, 26ULL, panel);
    framebuffer_fill_rect(16ULL, 40ULL, (uint64_t)term_w, 1ULL, line);
    framebuffer_fill_rect(16ULL, 40ULL + (uint64_t)term_h - 1ULL, (uint64_t)term_w, 1ULL, line);
    framebuffer_fill_rect(16ULL, 40ULL, 1ULL, (uint64_t)term_h, line);
    framebuffer_fill_rect(16ULL + (uint64_t)term_w - 1ULL, 40ULL, 1ULL, (uint64_t)term_h, line);
    desktop32_text(26U, 48U, "Terminal", text, panel);
    framebuffer_fill_rect(16ULL + (uint64_t)term_w + 12ULL, 40ULL, (uint64_t)sys_w, (uint64_t)term_h, panel);
    framebuffer_fill_rect(16ULL + (uint64_t)term_w + 12ULL, 40ULL, (uint64_t)sys_w, 26ULL, 0x001E293BU);
    desktop32_text(16U + term_w + 22U, 48U, "System Monitor", text, 0x001E293BU);
    desktop32_text(16U + term_w + 22U, 72U, "32-bit fb32", text, panel);
    framebuffer_fill_rect(40ULL, sh > 44U ? (uint64_t)(sh - 44U) : 0ULL, sw > 80U ? (uint64_t)(sw - 80U) : (uint64_t)sw, 36ULL, panel);
    desktop32_text(56U, sh > 32U ? sh - 32U : 8U, "Terminal  System Monitor  Mouse", text, panel);
    (void)gui32_cursor_set(sw / 2U, sh / 2U);
    (void)gui32_flush();
    {
        uint32_t cx = 16U + 12U;
        uint32_t cy = 40U + 26U + 12U;
        uint32_t cw = term_w > 28U ? term_w - 28U : term_w;
        uint32_t ch = term_h > 52U ? term_h - 52U : term_h;
        console_set_palette(0xE2E8F0U, 0x0B1220U);
        console_set_viewport((uint64_t)cx, (uint64_t)cy, (uint64_t)cw, (uint64_t)ch);
        console_set_framebuffer_output(1);
    }
    return 0;
}

int gui32_self_test(void) {
    uint32_t off;
    uint32_t pitch;
    gui32_init();
    priv32_enter_kernel();
    (void)fb32_set_mode(320U, 200U, FB32_FMT_XRGB8888);
    gui32_init();
    if (gui32_clip_push(8U, 8U, 64U, 48U) != 0 || gui32_clip_depth() != 1U) {
        return -1;
    }
    if (gui32_fill(10U, 10U, 16U, 16U, GUI32_COLOR_ACCENT) != 0 || gui32_dirty_count() == 0U) {
        return -1;
    }
    if (gui32_fill(0U, 0U, 4U, 4U, 0U) == 0) {
        return -1;
    }
    if (gui32_pixel_ok(0U, 0U) || !gui32_pixel_ok(10U, 10U)) {
        return -1;
    }
    pitch = fb32_pitch();
    off = gui32_pixel_offset(10U, 10U);
    if (pitch == 0U || off != (10U * pitch + 10U * (fb32_bpp() / 8U))) {
        return -1;
    }
    if (gui32_clip_pop() != 0) {
        return -1;
    }
    if (ui32_window_open(16U, 16U, 120U, 80U) != 0 || ui32_panel_draw(0U) != 0) {
        return -1;
    }
    if (ui32_meter(0U, 40U) != 0 || gui32_flush() != 0 || gui32_dirty_count() != 0U) {
        return -1;
    }
    if (gui32_frames() == 0U || gui32_paints() == 0U) {
        return -1;
    }
    if (gui32_set_theme(GUI32_THEME_DARK) != 0 || ui32_palette() == 0) {
        return -1;
    }
    if (ui32_raise(0U) != 0 || ui32_hit_test(18U, 18U, 0) != UI32_HIT_TITLE) {
        return -1;
    }
    if (gui32_cursor_set(20U, 20U) != 0 || gui32_cursor_move(24U, 24U) != 0) {
        return -1;
    }
    if (gui32_cursor_hide() != 0 || gui32_cursor_visible() != 0U) {
        return -1;
    }
    if (gui32_blit_rect(40U, 40U, 16U, 16U, 8U, 8U) != 0) {
        return -1;
    }
    if (ui32_button(50U, 50U, 24U, 12U, UI32_BTN_NORMAL) != 0 ||
        ui32_divider(50U, 70U, 24U, 0U) != 0 ||
        ui32_scrollbar(80U, 40U, 8U, 40U, UI32_SCROLL_VERT, 2U, 10U) != 0) {
        return -1;
    }
    return 0;
}
