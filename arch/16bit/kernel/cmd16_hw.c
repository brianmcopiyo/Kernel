#include "kernel16_internal.h"


int cmd16_hw(const char *line) {
    if (eq16(line, "net16")) {
        (void)net16_queue_frame(8u, 0x0001u);
        (void)net16_send_frame();
        console_puts("net16 len=");
        console_put_dec(net16_frame_length());
        console_puts(" seq=");
        console_put_dec(net16_sequence());
        console_puts(" flags=");
        console_put_dec(net16_flags());
        console_puts(" rx=");
        console_put_dec(net16_rx_count());
        console_puts(" tx=");
        console_put_dec(net16_tx_count());
        console_puts(" range-ok=");
        console_puts(net16_buffer_ok(0x10000UL, 16u) ? "1" : "0");
        console_puts(" range-bad=");
        console_puts(net16_buffer_ok(0xFFFF0UL, 32u) ? "1" : "0");
        console_puts(" status=");
        console_put_dec(net16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "time16")) {
        (void)net16_tick();
        (void)net16_rtc_step(3u);
        console_puts("time16 ticks=");
        console_put_dec(net16_tick_count());
        console_puts(" rtc=");
        console_put_dec(net16_rtc_seconds());
        console_puts(" status=");
        console_put_dec(net16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "dma16")) {
        (void)dma16_setup(0u, 0x1000u, 0x0100u, 8u, DMA16_DIR_WRITE);
        (void)dma16_start(0u);
        console_puts("dma16 channels=");
        console_put_dec(dma16_channel_count());
        console_puts(" xfers=");
        console_put_dec(dma16_transfer_count());
        console_puts(" range-ok=");
        console_puts(dma16_range_ok(0x1000u, 0x0000u, 16u) ? "1" : "0");
        console_puts(" range-bad=");
        console_puts(dma16_range_ok(0xFFFFu, 0xFFF0u, 32u) ? "1" : "0");
        console_puts(" status=");
        console_put_dec(dma16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "audit16")) {
        uint8_t buf[4];
        uint16_t sum;
        buf[0] = 0x01u;
        buf[1] = 0x02u;
        buf[2] = 0x03u;
        buf[3] = 0x04u;
        sum = audit16_checksum(buf, 4u);
        console_puts("audit16 sum=");
        console_put_dec(sum);
        console_puts(" events=");
        console_put_dec(audit16_event_count());
        console_puts(" last=");
        console_put_dec(audit16_last_event());
        console_puts(" status=");
        console_put_dec(dma16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "ipc16")) {
        struct ipc16_slot slot;
        (void)ipc16_send(1u, 2u, 9u, 4u);
        (void)ipc16_recv(2u, &slot);
        console_puts("ipc16 depth=");
        console_put_dec(ipc16_depth());
        console_puts(" code=");
        console_put_dec(slot.code);
        console_puts(" len=");
        console_put_dec(slot.length);
        console_puts(" range-ok=");
        console_puts(ipc16_range_ok(0x1000u, 0x0000u, 8u) ? "1" : "0");
        console_puts(" status=");
        console_put_dec(ipc16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "sync16")) {
        (void)sync16_mutex_acquire(3u);
        (void)sync16_mutex_acquire(4u);
        (void)sync16_sem_wait();
        console_puts("sync16 held=");
        console_put_dec(sync16_mutex_held());
        console_puts(" contend=");
        console_put_dec(sync16_mutex_contention());
        console_puts(" sem=");
        console_put_dec(sync16_sem_count());
        (void)sync16_mutex_release(3u);
        (void)sync16_sem_post();
        console_puts(" free=");
        console_puts(sync16_mutex_held() == 0u ? "1" : "0");
        console_puts(" status=");
        console_put_dec(ipc16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "tty16")) {
        (void)tty16_set_mode(TTY16_MODE_COOKED);
        (void)tty16_set_echo(TTY16_ECHO_ON);
        (void)tty16_set_cols(80u);
        console_puts("tty16 mode=");
        console_put_dec(tty16_mode());
        console_puts(" echo=");
        console_put_dec(tty16_echo());
        console_puts(" cols=");
        console_put_dec(tty16_cols());
        console_puts(" status=");
        console_put_dec(ipc16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "core16")) {
        (void)core16_check();
        console_puts("core16 ok=");
        console_put_dec(core16_ok());
        console_puts(" faults=");
        console_put_dec(core16_faults());
        console_puts(" mask=");
        console_put_dec(core16_mask());
        console_puts(" tasks=");
        console_put_dec(SCHED16_TASK_COUNT);
        console_puts(" status=");
        console_put_dec(core16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "inv16")) {
        (void)inv16_run();
        console_puts("inv16 ok=");
        console_put_dec(core16_ok());
        console_puts(" faults=");
        console_put_dec(core16_faults());
        console_puts(" status=");
        console_put_dec(core16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "vid16")) {
        (void)vid16_set_mode(VID16_MODE_TEXT80);
        (void)vid16_set_page(0u);
        (void)vid16_set_cursor(2u, 4u);
        (void)vid16_set_attribute(0x1Fu);
        (void)vid16_write_char('V');
        console_puts("vid16 mode=");
        console_put_dec(vid16_mode());
        console_puts(" rows=");
        console_put_dec(vid16_rows());
        console_puts(" cols=");
        console_put_dec(vid16_cols());
        console_puts(" page=");
        console_put_dec(vid16_page());
        console_puts(" cursor=");
        console_put_dec(vid16_cursor_row());
        console_puts(",");
        console_put_dec(vid16_cursor_col());
        console_puts(" range-ok=");
        console_puts(vid16_range_ok(0xB800u, 0x0000u, 160u) ? "1" : "0");
        console_puts(" status=");
        console_put_dec(vid16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "mode16")) {
        (void)mode16_set(VID16_MODE_TEXT40);
        console_puts("mode16 mode=");
        console_put_dec(mode16_get());
        console_puts(" cols=");
        console_put_dec(vid16_cols());
        console_puts(" status=");
        console_put_dec(vid16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "type16")) {
        (void)type16_set_glyph(8u, 8u);
        (void)type16_set_spacing(TYPE16_GAP_DEFAULT, TYPE16_WORD_DEFAULT, TYPE16_LINE_DEFAULT);
        (void)type16_set_margin(TYPE16_MARGIN_X_DEFAULT, TYPE16_MARGIN_Y_DEFAULT);
        console_puts("type16 gw=");
        console_put_dec(type16_glyph_w());
        console_puts(" gh=");
        console_put_dec(type16_glyph_h());
        console_puts(" adv=");
        console_put_dec(type16_char_adv());
        console_puts(" gap=");
        console_put_dec(type16_char_gap());
        console_puts(" word=");
        console_put_dec(type16_word_adv());
        console_puts(" line=");
        console_put_dec(type16_line_adv());
        console_puts(" margin=");
        console_put_dec(type16_margin_x());
        console_puts(",");
        console_put_dec(type16_margin_y());
        console_puts(" range-ok=");
        console_puts(vid16_range_ok(0xB800u, 0x0000u, 160u) ? "1" : "0");
        console_puts(" status=");
        console_put_dec(vid16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "term16")) {
        uint16_t i;
        (void)term16_set_flags(TERM16_FLAG_WRAP | TERM16_FLAG_SCROLL);
        (void)term16_clear();
        (void)term16_set_level(TERM16_LEVEL_INFO);
        {
            uint16_t width = (uint16_t)(TERM16_COLS - (TERM16_PAD_X * 2u));
            if (width == 0u) {
                width = TERM16_COLS;
            }
            for (i = 0u; i < width; i++) {
                (void)term16_put('B');
            }
        }
        (void)term16_log(TERM16_LEVEL_DEBUG, 2u);
        console_puts("term16 wrap=");
        console_put_dec((term16_flags() & TERM16_FLAG_WRAP) != 0u ? 1u : 0u);
        console_puts(" scroll=");
        console_put_dec((term16_flags() & TERM16_FLAG_SCROLL) != 0u ? 1u : 0u);
        console_puts(" level=");
        console_put_dec(term16_level());
        console_puts(" cursor=");
        console_put_dec(term16_cursor_row());
        console_puts(",");
        console_put_dec(term16_cursor_col());
        console_puts(" wraps=");
        console_put_dec(term16_wraps());
        console_puts(" seg=");
        console_put_dec(term16_segment());
        console_puts(" ch=");
        console_put_dec(term16_cell(TERM16_PAD_Y, TERM16_PAD_X)->ch);
        console_puts(" status=");
        console_put_dec(term16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "hint16") || starts16(line, "hint16 ")) {
        uint16_t hits = 0;
        uint16_t prefix = 't';
        if (starts16(line, "hint16 ") && line[7] != '\0') {
            prefix = (uint16_t)(uint8_t)line[7];
        }
        (void)term16_complete(prefix, &hits);
        (void)term16_hist_push(prefix);
        console_puts("hint16 hits=");
        console_put_dec(hits);
        console_puts(" tag=");
        console_putc((char)term16_tag(term16_level()));
        console_puts(" filter=");
        console_put_dec(term16_filter());
        console_puts(" status=");
        console_put_dec(term16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "filter16")) {
        (void)term16_set_filter(TERM16_LEVEL_INFO);
        console_puts("filter16 min=");
        console_put_dec(term16_filter());
        console_puts(" tags=IDWET status=");
        console_put_dec(term16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "hist16")) {
        console_puts("hist16 count=");
        console_put_dec(term16_hist_count());
        console_puts(" last=");
        console_put_dec(term16_hist_last());
        console_puts(" status=");
        console_put_dec(term16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "table16")) {
        console_puts("table16 pad=");
        console_put_dec(term16_table_pad(0u));
        console_puts(" cols=");
        console_put_dec(term16_cols());
        console_puts(" status=");
        console_put_dec(term16_status());
        console_putc('\n');
        return 0;
    }
    if (eq16(line, "bound16")) {
        arch_offset_t wrap = variant_offset16_add(0xFFF0u, 0x0020u);
        console_puts("wrap=");
        console_put_dec(wrap);
        console_puts(" para=");
        console_put_dec(variant_para_align16(0x0013u));
        console_puts(" align=");
        console_put_dec(variant_align16_up(0x0013u));
        console_puts(" csip=");
        console_put_dec(variant_cs_ip(0x07C0u, 0x0100u));
        console_puts(" dssi=");
        console_put_dec(variant_ds_si(0x1000u, wrap));
        console_puts(" ext-ok=");
        console_puts(variant_extent_ok(0x1000ull, 0x0020ull) ? "1" : "0");
        console_puts(" ext-bad=");
        console_puts(variant_extent_ok(0xFFF0ull, 0x0020ull) ? "1" : "0");
        console_puts(" real-ok=");
        console_puts(interrupt16_linear_ok(0xFFFFFu) ? "1" : "0");
        console_puts(" real-bad=");
        console_puts(interrupt16_linear_ok(0x100000u) ? "1" : "0");
        console_putc('\n');
        return 0;
    }
    return 1;
}
