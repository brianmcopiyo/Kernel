#include "paint_internal.h"

uint32_t rgb(uint8_t r, uint8_t g, uint8_t b) {
    return framebuffer_pack_rgb(r, g, b);
}

uint32_t col_desktop(void) {
    const ui_palette_bundle_t *b = gui_theme_bundle();
    if (b) {
        return b->desktop_bg;
    }
    return rgb(15, 23, 42);
}

uint32_t col_panel(void) {
    const ui_palette_bundle_t *b = gui_theme_bundle();
    if (b) {
        return b->top_bar_bg;
    }
    return rgb(17, 24, 39);
}

uint32_t col_term(void) {
    const ui_palette_bundle_t *b = gui_theme_bundle();
    if (b) {
        return b->term_bg;
    }
    return rgb(11, 18, 32);
}

uint32_t col_text(void) {
    const ui_palette_bundle_t *b = gui_theme_bundle();
    if (b) {
        return b->text_fg;
    }
    return rgb(226, 232, 240);
}

uint32_t col_muted(void) {
    return rgb(148, 163, 184);
}

uint32_t col_line(void) {
    const ui_palette_bundle_t *b = gui_theme_bundle();
    if (b) {
        return b->grid_line;
    }
    return rgb(51, 65, 85);
}

uint32_t col_accent(void) {
    const ui_palette_bundle_t *b = gui_theme_bundle();
    if (b) {
        return b->pill_active;
    }
    {
        const struct gui_palette *pal = gui_palette();
        if (pal != 0) {
            return pal->accent;
        }
    }
    return rgb(56, 189, 248);
}

uint32_t current_cursor_accent(void) {
    uint32_t accent = cursor_accent_color();
    if (accent != 0U) {
        return accent;
    }
    return col_accent();
}

void draw_glyph_occluded(uint64_t x, uint64_t y, char ch, uint32_t fg, uint32_t bg) {
    unsigned char uc = (unsigned char)ch;
    const uint8_t *glyph = (uc < 128U) ? font8x8_basic[uc] : font8x8_basic[(unsigned char)'?'];
    uint64_t gw = font_glyph_width();
    uint64_t gh = font_glyph_height();
    uint64_t cell_w = font_char_advance();
    uint64_t cell_h = font_line_leading();
    uint64_t row;
    uint64_t col;
    if (gw == 0ULL) {
        gw = 8ULL;
    }
    if (gh == 0ULL) {
        gh = 8ULL;
    }
    if (cell_w < gw) {
        cell_w = gw;
    }
    if (cell_h < gh) {
        cell_h = gh;
    }
    for (row = 0ULL; row < cell_h; row++) {
        uint8_t bits = (row < gh) ? glyph[row] : 0U;
        for (col = 0ULL; col < cell_w; col++) {
            int32_t px = (int32_t)(x + col);
            int32_t py = (int32_t)(y + row);
            uint32_t color;
            if (g_f2b_active) {
                if (pixel_covered_by_painted_fronts(g_f2b_order, g_f2b_front_limit, px, py)) {
                    continue;
                }
            } else if (paint_win_ctx >= 0 && point_occluded_by_higher_window(paint_win_ctx, px, py)) {
                continue;
            }
            if (clip_on && (px < clip_x || py < clip_y || px >= clip_x + clip_w || py >= clip_y + clip_h)) {
                continue;
            }
            color = bg;
            if (row < gh && col < gw && (bits & (uint8_t)(0x80u >> col)) != 0) {
                color = fg;
            }
            framebuffer_put_pixel(x + col, y + row, color);
        }
    }
}

void draw_str(uint64_t x, uint64_t y, const char *text, uint32_t fg, uint32_t bg) {
    uint64_t adv = font_char_advance();
    uint64_t lead = font_line_leading();
    if (adv == 0ULL) {
        adv = 10ULL;
    }
    if (lead == 0ULL) {
        lead = 14ULL;
    }
    if (!text) {
        return;
    }
    while (*text != '\0') {
        if (!damage_clip_active() || damage_overflow() != 0U || damage_intersects(x, y, adv, lead)) {
            if (g_f2b_active || paint_win_ctx >= 0) {
                draw_glyph_occluded(x, y, *text, fg, bg);
            } else {
                font_draw_glyph(x, y, *text, fg, bg);
            }
        }
        x += adv;
        text++;
    }
}

void draw_str_clipped(int32_t x, int32_t y, const char *text, uint32_t fg, uint32_t bg, int32_t cx, int32_t cy,
                      int32_t cw, int32_t ch) {
    int prev_clip = clip_on;
    int32_t prev_x = clip_x;
    int32_t prev_y = clip_y;
    int32_t prev_w = clip_w;
    int32_t prev_h = clip_h;
    clip_on = 1;
    clip_x = cx;
    clip_y = cy;
    clip_w = cw;
    clip_h = ch;
    draw_str((uint64_t)x, (uint64_t)y, text, fg, bg);
    clip_on = prev_clip;
    clip_x = prev_x;
    clip_y = prev_y;
    clip_w = prev_w;
    clip_h = prev_h;
}

void draw_glyph_checked(uint64_t x, uint64_t y, char ch, uint32_t fg, uint32_t bg) {
    if (g_f2b_active || paint_win_ctx >= 0) {
        draw_glyph_occluded(x, y, ch, fg, bg);
        return;
    }
    font_draw_glyph(x, y, ch, fg, bg);
}

void draw_u64(uint64_t x, uint64_t y, uint64_t value, uint32_t fg, uint32_t bg) {
    char buf[24];
    int n = 0;
    int i;
    uint64_t adv = font_char_advance();
    if (adv == 0ULL) {
        adv = 10ULL;
    }
    if (value == 0ULL) {
        draw_glyph_checked(x, y, '0', fg, bg);
        return;
    }
    while (value > 0ULL && n < 20) {
        buf[n++] = (char)('0' + (value % 10ULL));
        value /= 10ULL;
    }
    for (i = n - 1; i >= 0; i--) {
        draw_glyph_checked(x, y, buf[i], fg, bg);
        x += adv;
    }
}

void draw_hex64(uint64_t x, uint64_t y, uint64_t value, uint32_t fg, uint32_t bg) {
    const char hex[] = "0123456789abcdef";
    uint64_t adv = font_char_advance();
    unsigned int shift;
    if (adv == 0ULL) {
        adv = 10ULL;
    }
    draw_glyph_checked(x, y, '0', fg, bg);
    x += adv;
    draw_glyph_checked(x, y, 'x', fg, bg);
    x += adv;
    for (shift = 60U;; shift -= 4U) {
        draw_glyph_checked(x, y, hex[(value >> shift) & 0xFULL], fg, bg);
        x += adv;
        if (shift == 0U) {
            break;
        }
    }
}

const char *theme_name(void) {
    uint32_t t = gui_theme();
    if (t == GUI_THEME_LIGHT) {
        return "Light";
    }
    if (t == GUI_THEME_HIGH) {
        return "Contrast";
    }
    return "Dark";
}

int rect_inside(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint64_t ox, uint64_t oy, uint64_t ow,
                       uint64_t oh) {
    uint64_t x1;
    uint64_t y1;
    uint64_t ox1;
    uint64_t oy1;
    if (w == 0ULL || h == 0ULL || ow == 0ULL || oh == 0ULL) {
        return 0;
    }
    x1 = x + w;
    y1 = y + h;
    ox1 = ox + ow;
    oy1 = oy + oh;
    return (x >= ox && y >= oy && x1 <= ox1 && y1 <= oy1) ? 1 : 0;
}

int wallpaper_rect_obscured(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint64_t sw, uint64_t sh) {
    libgui_taskbar_t bar;
    uint32_t i;
    if (rect_inside(x, y, w, h, 0ULL, 0ULL, sw, DESKTOP_BAR_H)) {
        return 1;
    }
    desktop_dock_prepare(&bar, (int32_t)sw, (int32_t)sh);
    if (rect_inside(x, y, w, h, (uint64_t)bar.x, (uint64_t)bar.y, (uint64_t)bar.w, (uint64_t)bar.h)) {
        return 1;
    }
    for (i = 0U; i < GUI_WINDOW_MAX; i++) {
        uint64_t wx;
        uint64_t wy;
        uint64_t ww;
        uint64_t wh;
        if (widget_window_rect(i, &wx, &wy, &ww, &wh) != 0) {
            continue;
        }
        if (rect_inside(x, y, w, h, wx, wy, ww, wh)) {
            return 1;
        }
    }
    return 0;
}
