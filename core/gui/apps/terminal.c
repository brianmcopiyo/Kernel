#include "terminal.h"
#include "../paint_internal.h"
#include "../theme.h"
#include "../../../drivers/console/console.h"
#include "../../../drivers/gpu/font.h"
#include "../../../libgui/form.h"

uint64_t term_cx;
uint64_t term_cy;
uint64_t term_cw;
uint64_t term_ch;
int term_bound;

static void terminal_apply_palette(void) {
    const ui_palette_bundle_t *b = gui_theme_bundle();
    if (b) {
        console_set_palette(b->term_fg, b->term_bg);
    } else {
        console_set_palette(0xE2E8F0U, 0x0B1220U);
    }
}

static int terminal_bind_metrics(libgui_form_t *form) {
    int32_t cx;
    int32_t cy;
    int32_t cw;
    int32_t ch;
    if (widget_fill_form(term_id, form) != 0) {
        return -1;
    }
    if (form->minimized) {
        return 1;
    }
    libgui_form_client_rect(form, &cx, &cy, &cw, &ch);
    term_cx = (uint64_t)cx;
    term_cy = (uint64_t)cy;
    term_cw = (uint64_t)cw;
    term_ch = (uint64_t)ch;
    term_bound = 1;
    terminal_apply_palette();
    console_set_viewport((uint64_t)cx, (uint64_t)cy, (uint64_t)cw, (uint64_t)ch);
    return 0;
}

int terminal_fill_viewport(app_client_viewport_t *out) {
    if (!out || !term_bound) {
        return -1;
    }
    out->x = (int32_t)term_cx;
    out->y = (int32_t)term_cy;
    out->w = (int32_t)term_cw;
    out->h = (int32_t)term_ch;
    return 0;
}

void terminal_sync_viewport(void) {
    libgui_form_t form;
    (void)terminal_bind_metrics(&form);
}

void terminal_paint_chrome(void) {
    paint_window_chrome(term_id, "Terminal", col_term());
}

void terminal_bind_paint(void) {
    libgui_form_t form;
    int status;
    status = terminal_bind_metrics(&form);
    if (status < 0) {
        return;
    }
    paint_window_chrome(term_id, "Terminal", col_term());
    if (status > 0) {
        return;
    }
    if (clip_on) {
        console_replay_clipped((uint64_t)clip_x, (uint64_t)clip_y, (uint64_t)clip_w, (uint64_t)clip_h);
    } else {
        console_replay_viewport();
    }
}

void terminal_paint_client_front(struct gui_window *w, const ui_z_node_t *order, int32_t idx, ui_rect_t clip) {
    libgui_form_t form;
    int32_t prev_ctx;
    int status;
    (void)order;
    (void)w;
    (void)clip;
    g_f2b_front_limit = idx;
    status = terminal_bind_metrics(&form);
    if (status != 0) {
        return;
    }
    prev_ctx = paint_win_ctx;
    paint_win_ctx = (int32_t)term_id;
    if (clip_on) {
        console_replay_clipped((uint64_t)clip_x, (uint64_t)clip_y, (uint64_t)clip_w, (uint64_t)clip_h);
    } else {
        console_replay_viewport();
    }
    paint_win_ctx = prev_ctx;
}

void terminal_report_console_damage(uint64_t x, uint64_t y, uint64_t w, uint64_t h) {
    (void)damage_add_rect(x, y, w, h);
}

void terminal_report_row_damage(uint32_t row) {
    uint64_t x;
    uint64_t y;
    uint64_t w;
    uint64_t h;
    uint64_t lead;
    console_get_viewport(&x, &y, &w, &h);
    lead = font_line_leading();
    if (lead == 0ULL) {
        lead = 14ULL;
    }
    (void)damage_add_rect(x, y + ((uint64_t)row * lead), w, lead);
}
