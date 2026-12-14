#include "sysmon.h"
#include "../paint_internal.h"
#include "../widget.h"
#include "../surface.h"
#include "../../sched.h"
#include "../../job.h"
#include "../../../arch/variant.h"
#include "../../../mm/pmm.h"
#include "../../../drivers/gpu/font.h"
#include "../../../libgui/libgui.h"

void sysmon_paint_chrome(void) {
    paint_window_chrome(sys_id, "System Monitor", col_panel());
}

int sysmon_fill_client_damage(app_client_damage_t *out) {
    struct gui_window *sys;
    int32_t cx;
    int32_t cy;
    int32_t cw;
    int32_t ch;
    int32_t client_h;
    if (!out) {
        return -1;
    }
    sys = window_slot_active((int32_t)sys_id);
    if (!sys || sys->minimized) {
        return -1;
    }
    cx = (int32_t)sys->x + 8;
    cy = (int32_t)sys->y + (int32_t)GUI_TITLE_PX + 8;
    cw = (int32_t)sys->w - 16;
    ch = 96;
    client_h = window_current_height(sys) - (int32_t)GUI_TITLE_PX - 16;
    if (ch > client_h) {
        ch = client_h;
    }
    if (cw <= 0 || ch <= 0) {
        return -1;
    }
    out->x = cx;
    out->y = cy;
    out->w = cw;
    out->h = ch;
    return 0;
}

void sysmon_mark_tick_dirty(void) {
    app_client_damage_t region;
    if (sysmon_fill_client_damage(&region) != 0) {
        return;
    }
    surface_mark_dirty(region.x, region.y, region.w, region.h);
    mark_overlapping_intersection_dirty((int32_t)sys_id);
}

void sysmon_paint(uint64_t sw, uint64_t sh) {
    uint64_t x;
    uint64_t y;
    uint64_t w;
    uint64_t h;
    uint64_t cx;
    uint64_t cy;
    uint64_t lead;
    uint32_t bg;
    struct pmm_stats stats;
    uint32_t pct;
    (void)sw;
    (void)sh;
    if (widget_window_rect(sys_id, &x, &y, &w, &h) != 0) {
        return;
    }
    bg = col_panel();
    if (!g_f2b_active) {
        paint_window_chrome(sys_id, "System Monitor", bg);
    }
    lead = font_line_leading();
    if (lead == 0ULL) {
        lead = 14ULL;
    }
    cx = x + DESKTOP_PAD;
    cy = y + GUI_TITLE_PX + 8ULL;
    stats = pmm_get_stats();
    if (!clip_on || span_hits((int32_t)cx, (int32_t)cy, 220, (int32_t)lead, clip_x, clip_y, clip_w, clip_h)) {
        draw_str(cx, cy, "Architecture  64-bit", col_text(), bg);
    }
    cy += lead;
    if (!clip_on || span_hits((int32_t)cx, (int32_t)cy, 220, (int32_t)lead, clip_x, clip_y, clip_w, clip_h)) {
        draw_str(cx, cy, "Base", col_muted(), bg);
        draw_hex64(cx + 50ULL, cy, variant_kernel_base(), col_text(), bg);
    }
    cy += lead;
    if (!clip_on || span_hits((int32_t)cx, (int32_t)cy, 220, (int32_t)lead, clip_x, clip_y, clip_w, clip_h)) {
        draw_str(cx, cy, "Free pages", col_muted(), bg);
        draw_u64(cx + 100ULL, cy, stats.free_pages, col_text(), bg);
    }
    cy += lead;
    if (!clip_on || span_hits((int32_t)cx, (int32_t)cy, 160, (int32_t)lead, clip_x, clip_y, clip_w, clip_h)) {
        draw_str(cx, cy, "Tasks", col_muted(), bg);
        draw_u64(cx + 60ULL, cy, (uint64_t)sched_runnable_count(), col_text(), bg);
    }
    cy += lead;
    if (!clip_on || span_hits((int32_t)cx, (int32_t)cy, 160, (int32_t)lead, clip_x, clip_y, clip_w, clip_h)) {
        draw_str(cx, cy, "Jobs", col_muted(), bg);
        draw_u64(cx + 50ULL, cy, (uint64_t)job_count(), col_text(), bg);
    }
    cy += lead;
    if (!clip_on || span_hits((int32_t)cx, (int32_t)cy, 220, (int32_t)lead, clip_x, clip_y, clip_w, clip_h)) {
        draw_str(cx, cy, "GPU  Limine Linear FB", col_text(), bg);
    }
    cy += lead + 4ULL;
    if (stats.total_pages == 0ULL) {
        pct = 0U;
    } else if (stats.free_pages >= stats.total_pages) {
        pct = 100U;
    } else {
        pct = (uint32_t)((stats.free_pages * 100ULL) / stats.total_pages);
    }
    if (clip_on) {
        paint_clipped_fill((int32_t)cx, (int32_t)cy, w > 32ULL ? (int32_t)(w - 32ULL) : 8, 8, clip_x, clip_y, clip_w,
                           clip_h, col_line());
    } else {
        (void)libgui_surface_fill(cx, cy, w > 32ULL ? w - 32ULL : 8ULL, 8ULL, col_line());
    }
    if (pct > 0U && w > 32ULL) {
        uint64_t fill = ((w - 32ULL) * (uint64_t)pct) / 100ULL;
        if (clip_on) {
            paint_clipped_fill((int32_t)cx, (int32_t)cy, (int32_t)(fill == 0ULL ? 1ULL : fill), 8, clip_x, clip_y, clip_w,
                               clip_h, col_accent());
        } else {
            (void)libgui_surface_fill(cx, cy, fill == 0ULL ? 1ULL : fill, 8ULL, col_accent());
        }
    }
}
