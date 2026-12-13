#include "taskbar.h"
#include "bridge.h"

static int taskbar_occlude_enable;
static uint32_t g_tb_bg = 0x111827U;
static uint32_t g_tb_border = 0x334155U;
static uint32_t g_tb_active = 0xd97706U;
static uint32_t g_tb_inactive = 0x1e293bU;
static uint32_t g_tb_text = 0xf8fafcU;
static int g_tb_theme_ready;

void paint_span_unoccluded(int32_t win_id, int32_t rx, int32_t ry, int32_t rw, int32_t rh, int32_t dx, int32_t dy,
                           int32_t dw, int32_t dh, uint32_t color);

static int32_t tb_min_i32(int32_t a, int32_t b) {
    return a < b ? a : b;
}

static int32_t tb_max_i32(int32_t a, int32_t b) {
    return a > b ? a : b;
}

void libgui_taskbar_store_theme_colors(uint32_t bg, uint32_t border, uint32_t active, uint32_t inactive,
                                       uint32_t text) {
    g_tb_bg = bg;
    g_tb_border = border;
    g_tb_active = active;
    g_tb_inactive = inactive;
    g_tb_text = text;
    g_tb_theme_ready = 1;
}

static libgui_pill_t clamp_box_inside_bar(int32_t x, int32_t y, int32_t w, int32_t h, int32_t bar_x, int32_t bar_w,
                                          int32_t pad) {
    libgui_pill_t out;
    int32_t min_x = bar_x + pad;
    int32_t max_x = bar_x + bar_w - pad;
    int32_t cx = x < min_x ? min_x : x;
    int32_t cw = w > 16 ? w : 16;
    if (cx + cw > max_x) {
        cw = max_x - cx;
    }
    if (cw < 0) {
        cw = 0;
    }
    out.x = cx;
    out.y = y;
    out.w = cw;
    out.h = h;
    return out;
}

void libgui_taskbar_set_occlude(int enable) {
    taskbar_occlude_enable = enable ? 1 : 0;
}

static void tb_span_sink(const surface_span_cmd_t *cmd, void *user_ctx) {
    (void)user_ctx;
    if (!cmd) {
        return;
    }
    (void)libgui_surface_fill((uint64_t)cmd->x, (uint64_t)cmd->y, (uint64_t)cmd->w, (uint64_t)cmd->h, cmd->color);
}

static void tb_fill_clipped(int32_t rx, int32_t ry, int32_t rw, int32_t rh, int32_t dx, int32_t dy, int32_t dw,
                            int32_t dh, uint32_t color) {
    if (taskbar_occlude_enable) {
        paint_span_unoccluded(-1, rx, ry, rw, rh, dx, dy, dw, dh, color);
        return;
    }
    {
        int32_t x0 = tb_max_i32(rx, dx);
        int32_t y0 = tb_max_i32(ry, dy);
        int32_t x1 = tb_min_i32(rx + rw, dx + dw);
        int32_t y1 = tb_min_i32(ry + rh, dy + dh);
        if (x1 > x0 && y1 > y0) {
            libgui_surface_emit_rect(x0, y0, x1 - x0, y1 - y0, color, tb_span_sink, 0);
        }
    }
}

static int pill_hit(const libgui_pill_t *pill, int32_t px, int32_t py) {
    if (!pill) {
        return 0;
    }
    return px >= pill->x && px < pill->x + pill->w && py >= pill->y && py < pill->y + pill->h;
}

void libgui_taskbar_layout(libgui_taskbar_t *bar, int32_t screen_w, int32_t screen_h, int32_t bar_h, int32_t margin_x,
                           int32_t margin_bottom) {
    int32_t w;
    int32_t py;
    int32_t ph;
    int32_t cx;
    if (!bar) {
        return;
    }
    w = screen_w - margin_x * 2;
    if (w < 240) {
        w = screen_w;
        margin_x = 0;
    }
    bar->x = margin_x;
    bar->w = w;
    bar->h = bar_h > 0 ? bar_h : 36;
    bar->y = screen_h - bar->h - margin_bottom;
    if (bar->y < 0) {
        bar->y = 0;
    }
    if (g_tb_theme_ready) {
        bar->bg_color = g_tb_bg;
        bar->border_color = g_tb_border;
        bar->active_color = g_tb_active;
        bar->inactive_color = g_tb_inactive;
        bar->text_color = g_tb_text;
    } else {
        bar->bg_color = 0x111827U;
        bar->border_color = 0x334155U;
        bar->active_color = 0xd97706U;
        bar->inactive_color = 0x1e293bU;
        bar->text_color = 0xf8fafcU;
    }
    py = bar->y + 6;
    ph = bar->h - 12 > 10 ? bar->h - 12 : 10;
    cx = bar->x + 12;
    bar->term_box = clamp_box_inside_bar(cx, py, 96, ph, bar->x, bar->w, 8);
    cx = bar->term_box.x + bar->term_box.w + 12;
    bar->sysmon_box = clamp_box_inside_bar(cx, py, 136, ph, bar->x, bar->w, 8);
    cx = bar->sysmon_box.x + bar->sysmon_box.w + 12;
    bar->about_box = clamp_box_inside_bar(cx, py, 76, ph, bar->x, bar->w, 8);
    cx = bar->about_box.x + bar->about_box.w + 14;
    bar->theme_box = clamp_box_inside_bar(cx, py, 80, ph, bar->x, bar->w, 8);
}

void libgui_taskbar_set_palette(libgui_taskbar_t *bar, uint32_t bg, uint32_t border, uint32_t active, uint32_t inactive,
                                uint32_t text) {
    if (!bar) {
        return;
    }
    bar->bg_color = bg;
    bar->border_color = border;
    bar->active_color = active;
    bar->inactive_color = inactive;
    bar->text_color = text;
}

void libgui_taskbar_paint_chrome(const libgui_taskbar_t *bar, int32_t dx, int32_t dy, int32_t dw, int32_t dh) {
    if (!bar || bar->w <= 0 || bar->h <= 0 || dw <= 0 || dh <= 0) {
        return;
    }
    tb_fill_clipped(bar->x, bar->y, bar->w, bar->h, dx, dy, dw, dh, bar->bg_color);
    tb_fill_clipped(bar->x, bar->y, bar->w, 1, dx, dy, dw, dh, bar->border_color);
    tb_fill_clipped(bar->x, bar->y + bar->h - 1, bar->w, 1, dx, dy, dw, dh, bar->border_color);
    tb_fill_clipped(bar->x, bar->y, 1, bar->h, dx, dy, dw, dh, bar->border_color);
    tb_fill_clipped(bar->x + bar->w - 1, bar->y, 1, bar->h, dx, dy, dw, dh, bar->border_color);
}

void libgui_taskbar_paint_damaged(const libgui_taskbar_t *bar, int32_t dx, int32_t dy, int32_t dw, int32_t dh,
                                  int32_t active_slot) {
    uint32_t c_term;
    uint32_t c_sys;
    uint32_t c_abt;
    if (!bar || bar->w <= 0 || bar->h <= 0 || dw <= 0 || dh <= 0) {
        return;
    }
    libgui_taskbar_paint_chrome(bar, dx, dy, dw, dh);
    c_term = active_slot == 0 ? bar->active_color : bar->inactive_color;
    c_sys = active_slot == 1 ? bar->active_color : bar->inactive_color;
    c_abt = active_slot == 2 ? bar->active_color : bar->inactive_color;
    tb_fill_clipped(bar->term_box.x, bar->term_box.y, bar->term_box.w, bar->term_box.h, dx, dy, dw, dh, c_term);
    tb_fill_clipped(bar->sysmon_box.x, bar->sysmon_box.y, bar->sysmon_box.w, bar->sysmon_box.h, dx, dy, dw, dh, c_sys);
    tb_fill_clipped(bar->about_box.x, bar->about_box.y, bar->about_box.w, bar->about_box.h, dx, dy, dw, dh, c_abt);
    tb_fill_clipped(bar->theme_box.x, bar->theme_box.y, bar->theme_box.w, bar->theme_box.h, dx, dy, dw, dh,
                    bar->inactive_color);
}

int libgui_taskbar_hit(const libgui_taskbar_t *bar, int32_t px, int32_t py) {
    if (!bar) {
        return LIBGUI_TASKBAR_HIT_NONE;
    }
    if (px < bar->x || py < bar->y || px >= bar->x + bar->w || py >= bar->y + bar->h) {
        return LIBGUI_TASKBAR_HIT_NONE;
    }
    if (pill_hit(&bar->term_box, px, py)) {
        return LIBGUI_TASKBAR_HIT_TERM;
    }
    if (pill_hit(&bar->sysmon_box, px, py)) {
        return LIBGUI_TASKBAR_HIT_SYSMON;
    }
    if (pill_hit(&bar->about_box, px, py)) {
        return LIBGUI_TASKBAR_HIT_ABOUT;
    }
    if (pill_hit(&bar->theme_box, px, py)) {
        return LIBGUI_TASKBAR_HIT_THEME;
    }
    return LIBGUI_TASKBAR_HIT_BAR;
}
