#include "internal.h"


int cmd32_hw(const char *line) {
    if (eq32(line, "net32")) {
        int sock;
        priv32_enter_kernel();
        (void)net32_queue_rx(32u);
        (void)net32_queue_tx(32u);
        (void)net32_process();
        sock = net32_socket_open(NET32_SOCK_UDP, 1234u, 0x0A000202u, 9u);
        console_puts("net32 rx=");
        console_put_dec(net32_rx_packets());
        console_puts(" tx=");
        console_put_dec(net32_tx_packets());
        console_puts(" link=");
        console_put_dec(net32_link_up());
        console_puts(" socks=");
        console_put_dec(net32_socket_count());
        console_puts(" ring=");
        console_put_dec(net32_ring_depth());
        console_puts(" status=");
        console_put_dec(net32_status());
        if (sock >= 0) {
            (void)net32_socket_close((uint32_t)sock);
        }
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "bus32")) {
        priv32_enter_kernel();
        (void)net32_bus_scan();
        (void)net32_tick();
        console_puts("bus32 pci=");
        console_put_dec(net32_pci_devices());
        console_puts(" ticks=");
        console_put_dec(net32_uptime_ticks());
        console_puts(" ipv4=");
        console_put_dec(net32_ipv4_addr());
        console_puts(" mac=");
        console_put_dec(net32_mac_lo());
        console_puts(" status=");
        console_put_dec(net32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "dma32")) {
        priv32_enter_kernel();
        (void)dma32_submit(0xC0001000u, 64u, DMA32_DIR_TO_DEV);
        (void)dma32_process();
        (void)pwr32_set_state(PWR32_S0);
        (void)pwr32_kick_watchdog();
        console_puts("dma32 ring=");
        console_put_dec(dma32_ring_depth());
        console_puts(" done=");
        console_put_dec(dma32_completed());
        console_puts(" power=");
        console_put_dec(pwr32_state());
        console_puts(" wdog=");
        console_put_dec(pwr32_watchdog());
        console_puts(" status=");
        console_put_dec(dma32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "audit32")) {
        priv32_enter_kernel();
        (void)audit32_record(AUDIT32_EVENT_POLICY, 7u);
        (void)audit32_record(AUDIT32_EVENT_DENY, PRIV32_STATUS_DENIED);
        console_puts("audit32 events=");
        console_put_dec(audit32_count());
        console_puts(" dropped=");
        console_put_dec(audit32_dropped());
        console_puts(" status=");
        console_put_dec(dma32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "ipc32")) {
        struct ipc32_message msg;
        priv32_enter_kernel();
        (void)ipc32_post(1u, 2u, 0x55AAu);
        (void)ipc32_take(2u, &msg);
        console_puts("ipc32 depth=");
        console_put_dec(ipc32_depth());
        console_puts(" seq=");
        console_put_dec(msg.sequence);
        console_puts(" tag=");
        console_put_dec(msg.tag);
        console_puts(" status=");
        console_put_dec(ipc32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "sync32")) {
        priv32_enter_kernel();
        (void)sync32_mutex_try(7u);
        (void)sync32_mutex_try(8u);
        (void)sync32_sem_wait();
        console_puts("sync32 held=");
        console_put_dec(sync32_mutex_held());
        console_puts(" contend=");
        console_put_dec(sync32_mutex_contention());
        console_puts(" waiters=");
        console_put_dec(sync32_mutex_waiters());
        console_puts(" sem=");
        console_put_dec(sync32_sem_count());
        (void)sync32_mutex_release(7u);
        (void)sync32_sem_post();
        console_puts(" free=");
        console_puts(sync32_mutex_held() == 0u ? "1" : "0");
        console_puts(" status=");
        console_put_dec(ipc32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "drv32")) {
        priv32_enter_kernel();
        (void)drv32_register("tty", 1u, 4u, 0u);
        (void)drv32_open("tty");
        console_puts("drv32 count=");
        console_put_dec(drv32_count());
        console_puts(" name=");
        console_puts(drv32_get(0)->name);
        console_puts(" opens=");
        console_put_dec(drv32_get(0)->opens);
        console_puts(" status=");
        console_put_dec(ipc32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "core32")) {
        priv32_enter_kernel();
        (void)core32_check();
        console_puts("core32 ok=");
        console_put_dec(core32_ok());
        console_puts(" faults=");
        console_put_dec(core32_faults());
        console_puts(" mask=");
        console_put_dec(core32_mask());
        console_puts(" tasks=");
        console_put_dec(SCHED32_TASK_COUNT);
        console_puts(" status=");
        console_put_dec(core32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "inv32")) {
        priv32_enter_kernel();
        (void)inv32_run();
        console_puts("inv32 ok=");
        console_put_dec(core32_ok());
        console_puts(" faults=");
        console_put_dec(core32_faults());
        console_puts(" status=");
        console_put_dec(core32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "fb32")) {
        priv32_enter_kernel();
        (void)fb32_set_mode(320u, 200u, FB32_FMT_XRGB8888);
        (void)fb32_set_clip(0u, 0u, 320u, 200u);
        (void)fb32_clear(0u);
        (void)fb32_fill(8u, 8u, 16u, 16u, 0x00FF00u);
        (void)fb32_blit(24u, 24u, 8u, 8u, 8u, 8u);
        console_puts("fb32 w=");
        console_put_dec(fb32_width());
        console_puts(" h=");
        console_put_dec(fb32_height());
        console_puts(" pitch=");
        console_put_dec(fb32_pitch());
        console_puts(" bpp=");
        console_put_dec(fb32_bpp());
        console_puts(" fills=");
        console_put_dec(fb32_fills());
        console_puts(" blits=");
        console_put_dec(fb32_blits());
        console_puts(" status=");
        console_put_dec(fb32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "gpu32")) {
        priv32_enter_kernel();
        (void)gpu32_set_color(0x00FFFFFFu);
        (void)gpu32_set_cursor(3u, 5u);
        console_puts("gpu32 active=");
        console_put_dec(gpu32_active());
        console_puts(" cmds=");
        console_put_dec(gpu32_commands());
        console_puts(" cursor=");
        console_put_dec(gpu32_cursor_row());
        console_puts(",");
        console_put_dec(gpu32_cursor_col());
        console_puts(" color=");
        console_put_dec(gpu32_color());
        console_puts(" status=");
        console_put_dec(fb32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "type32")) {
        priv32_enter_kernel();
        (void)fb32_set_mode(320u, 200u, FB32_FMT_XRGB8888);
        (void)fb32_set_clip(0u, 0u, 320u, 200u);
        (void)type32_set_glyph(8u, 8u);
        (void)type32_set_spacing(TYPE32_GAP_DEFAULT, TYPE32_WORD_DEFAULT, TYPE32_LEAD_DEFAULT);
        (void)type32_set_margins(TYPE32_MARGIN_DEFAULT, TYPE32_MARGIN_DEFAULT, 320u, 200u);
        (void)type32_set_colors(0x00FFFFFFu, 0u);
        (void)type32_plot_char(0u, 0u, 0);
        console_puts("type32 gw=");
        console_put_dec(type32_glyph_w());
        console_puts(" gh=");
        console_put_dec(type32_glyph_h());
        console_puts(" adv=");
        console_put_dec(type32_char_adv());
        console_puts(" gap=");
        console_put_dec(type32_char_gap());
        console_puts(" word=");
        console_put_dec(type32_word_gap());
        console_puts(" lead=");
        console_put_dec(type32_line_leading());
        console_puts(" pitch=");
        console_put_dec(fb32_pitch());
        console_puts(" off=");
        console_put_dec(fb32_pixel_offset(2u, 1u));
        console_puts(" glyphs=");
        console_put_dec(fb32_glyphs());
        console_puts(" status=");
        console_put_dec(fb32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "term32")) {
        uint32_t i;
        priv32_enter_kernel();
        (void)term32_set_flags(TERM32_FLAG_WRAP | TERM32_FLAG_SCROLL | TERM32_FLAG_ANSI);
        (void)term32_set_color(7u, 0u);
        (void)term32_clear();
        {
            uint32_t width = (uint32_t)(TERM32_COLS - (TERM32_PAD_X * 2u));
            if (width == 0u) {
                width = TERM32_COLS;
            }
            for (i = 0u; i < width; i++) {
                (void)term32_put('C');
            }
        }
        (void)term32_log(TERM32_LEVEL_ERROR, 3u);
        (void)drv32_register("term", 1u, 5u, 0u);
        console_puts("term32 wrap=");
        console_put_dec((term32_flags() & TERM32_FLAG_WRAP) != 0u ? 1u : 0u);
        console_puts(" scroll=");
        console_put_dec((term32_flags() & TERM32_FLAG_SCROLL) != 0u ? 1u : 0u);
        console_puts(" ansi=");
        console_put_dec((term32_flags() & TERM32_FLAG_ANSI) != 0u ? 1u : 0u);
        console_puts(" level=");
        console_put_dec(term32_level());
        console_puts(" dirty=");
        console_put_dec(term32_dirty_rows());
        console_puts(" wraps=");
        console_put_dec(term32_wraps());
        console_puts(" logs=");
        console_put_dec(term32_log_count());
        console_puts(" ch=");
        console_put_dec(term32_cell(TERM32_PAD_Y, TERM32_PAD_X)->ch);
        console_puts(" status=");
        console_put_dec(term32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "search32")) {
        uint32_t hits = 0;
        (void)term32_search(3u, &hits);
        console_puts("search32 hits=");
        console_put_dec(hits);
        console_puts(" logs=");
        console_put_dec(term32_log_count());
        console_puts(" status=");
        console_put_dec(term32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "theme32")) {
        (void)term32_set_theme(TERM32_THEME_DEFAULT);
        console_puts("theme32 id=");
        console_put_dec(term32_theme());
        console_puts(" ansi=");
        console_put_dec((term32_flags() & TERM32_FLAG_ANSI) != 0u ? 1u : 0u);
        console_puts(" fg=");
        console_put_dec(term32_fg());
        console_puts(" status=");
        console_put_dec(term32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "filter32")) {
        (void)term32_set_filter(TERM32_LEVEL_INFO);
        console_puts("filter32 min=");
        console_put_dec(term32_filter());
        console_puts(" tags=IDWETSF status=");
        console_put_dec(term32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "table32")) {
        console_puts("table32 pad=");
        console_put_dec(term32_table_pad(0u));
        console_puts(" progress=");
        console_put_dec(term32_progress(40u));
        console_puts(" status=");
        console_put_dec(term32_status());
        console_putc('\n');
        return 0;
    }
    if (eq32(line, "gui32")) {
        priv32_enter_kernel();
        (void)fb32_set_mode(320u, 200u, FB32_FMT_XRGB8888);
        gui32_init();
        (void)gui32_set_theme(GUI32_THEME_DARK);
        (void)gui32_clip_push(8u, 8u, 200u, 160u);
        (void)gui32_fill(12u, 12u, 40u, 24u, GUI32_COLOR_ACCENT);
        (void)gui32_border(12u, 12u, 40u, 24u, GUI32_COLOR_FRAME);
        (void)gui32_blit_rect(20u, 20u, 12u, 12u, 8u, 8u);
        (void)gui32_cursor_set(16u, 16u);
        (void)gui32_cursor_move(18u, 18u);
        (void)gui32_flush();
        (void)gui32_cursor_hide();
        (void)gui32_clip_pop();
        console_puts("gui32 dirty=");
        console_put_dec(gui32_dirty_count());
        console_puts(" frames=");
        console_put_dec(gui32_frames());
        console_puts(" paints=");
        console_put_dec(gui32_paints());
        console_puts(" clip=");
        console_put_dec(gui32_clip_depth());
        console_puts(" off=");
        console_put_dec(gui32_pixel_offset(12u, 12u));
        console_puts(" theme=");
        console_put_dec(gui32_theme());
        console_puts(" cursor=");
        console_put_dec(gui32_cursor_visible());
        console_puts(" status=");
        console_put_dec(gui32_status());
        console_putc('\n');
        (void)gui32_desktop_present();
        return 0;
    }
    if (eq32(line, "ui32")) {
        priv32_enter_kernel();
        (void)fb32_set_mode(320u, 200u, FB32_FMT_XRGB8888);
        gui32_init();
        (void)ui32_window_open(16u, 16u, 120u, 80u);
        (void)ui32_window_open(40u, 40u, 100u, 70u);
        (void)ui32_raise(0u);
        (void)ui32_panel_draw(0u);
        (void)ui32_meter(0u, 40u);
        (void)ui32_button(24u, 36u, 32u, 12u, UI32_BTN_FOCUS);
        (void)ui32_label(24u, 36u);
        (void)ui32_divider(24u, 52u, 40u, 0u);
        (void)ui32_scrollbar(120u, 32u, 8u, 40u, UI32_SCROLL_VERT, 3u, 10u);
        (void)ui32_window_move(0u, 20u, 18u);
        (void)gui32_flush();
        console_puts("ui32 windows=");
        console_put_dec(ui32_window_count());
        console_puts(" focus=");
        console_put_dec(ui32_focus());
        console_puts(" frames=");
        console_put_dec(gui32_frames());
        console_puts(" dirty=");
        console_put_dec(gui32_dirty_count());
        console_puts(" hit=");
        console_put_dec(ui32_hit_test(22u, 20u, 0));
        console_puts(" status=");
        console_put_dec(gui32_status());
        console_putc('\n');
        (void)gui32_desktop_present();
        return 0;
    }
    if (eq32(line, "bound32")) {
        arch_addr_t sample = 0xC0401080u;
        console_puts("align=");
        console_put_dec(variant_page_align(sample));
        console_puts(" pdi=");
        console_put_dec(variant_page_dir_index(sample));
        console_puts(" pti=");
        console_put_dec(variant_page_table_index(sample));
        console_puts(" off=");
        console_put_dec(variant_page_offset32(sample));
        console_puts(" desc=");
        console_puts(variant_descriptor_pack(0u, 0xFFFFFu, 0x9Au, 0xCu) != 0ull ? "1" : "0");
        console_puts(" gate=");
        console_puts(variant_gate_pack(0xC0001234u, 0x0008u, 0x8Eu) != 0ull ? "1" : "0");
        console_puts(" ext-ok=");
        console_puts(variant_extent_ok(ARCH_KERNEL_BASE, (uint64_t)ARCH_PAGE_SIZE) ? "1" : "0");
        console_puts(" ext-bad=");
        console_puts(variant_extent_ok(0xFFFFFFFFull, 0x10ull) ? "1" : "0");
        console_putc('\n');
        return 0;
    }
    return 1;
}
