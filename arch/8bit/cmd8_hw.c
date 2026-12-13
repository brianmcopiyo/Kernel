#include "kernel8_internal.h"


int cmd8_hw(const char *line) {
    if (eq8(line, "net8")) {
        uint8_t value = 0;
        (void)net8_push_rx(0x41u);
        (void)net8_push_tx(0x42u);
        (void)net8_pop_rx(&value);
        console_puts("net8 rx=");
        emit8_u8(net8_rx_count());
        console_puts(" tx=");
        emit8_u8(net8_tx_count());
        console_puts(" frame=");
        emit8_u8(net8_frame_len());
        console_puts(" lsr=");
        emit8_u8(net8_line_status());
        console_puts(" value=");
        emit8_u8(value);
        console_puts(" status=");
        emit8_u8(net8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "io8")) {
        (void)net8_tick();
        (void)net8_command_step();
        console_puts("io8 uptime=");
        emit8_u8(net8_uptime());
        console_puts(" cmds=");
        emit8_u8(net8_command_count());
        console_puts(" bank-ok=");
        console_puts(priv8_bank_allowed(g_reg8_bank) ? "1" : "0");
        console_puts(" port-ok=");
        console_puts(priv8_port_allowed(0x3Fu) ? "1" : "0");
        console_puts(" status=");
        emit8_u8(net8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "pwr8")) {
        (void)pwr8_enter_idle();
        (void)pwr8_enter_low();
        (void)pwr8_enter_active();
        console_puts("pwr8 state=");
        emit8_u8(pwr8_state());
        console_puts(" events=");
        emit8_u8(audit8_event_count());
        console_puts(" last=");
        emit8_u8(audit8_last_event());
        console_puts(" status=");
        emit8_u8(audit8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "audit8")) {
        uint8_t buf[4];
        uint8_t sum;
        buf[0] = 0x11u;
        buf[1] = 0x22u;
        buf[2] = 0x33u;
        buf[3] = 0x44u;
        sum = audit8_checksum(buf, 4u);
        (void)audit8_record(AUDIT8_EVENT_CHECK);
        console_puts("audit8 sum=");
        emit8_u8(sum);
        console_puts(" events=");
        emit8_u8(audit8_event_count());
        console_puts(" last=");
        emit8_u8(audit8_last_event());
        console_puts(" bank-ok=");
        console_puts(priv8_bank_allowed(1u) ? "1" : "0");
        console_puts(" status=");
        emit8_u8(audit8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "ipc8")) {
        uint8_t value = 0;
        (void)ipc8_post(0x5Au);
        (void)ipc8_signal_raise();
        (void)ipc8_take(&value);
        console_puts("ipc8 mail=");
        emit8_u8(value);
        console_puts(" signal=");
        emit8_u8(ipc8_signal());
        console_puts(" status=");
        emit8_u8(ipc8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "sync8")) {
        (void)sync8_try_lock(1u);
        (void)sync8_try_lock(2u);
        console_puts("sync8 held=");
        emit8_u8(sync8_held());
        console_puts(" owner=");
        emit8_u8(sync8_owner());
        console_puts(" contend=");
        emit8_u8(sync8_contention());
        (void)sync8_unlock(1u);
        console_puts(" free=");
        emit8_u8(sync8_held() == 0u ? 1u : 0u);
        console_puts(" status=");
        emit8_u8(ipc8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "con8")) {
        (void)con8_set_echo(CON8_ECHO_ON);
        (void)con8_set_verbosity(CON8_VERB_NORMAL);
        (void)con8_put('\n');
        (void)con8_put('x');
        (void)con8_put('y');
        console_puts("con8 echo=");
        emit8_u8(con8_echo());
        console_puts(" verb=");
        emit8_u8(con8_verbosity());
        console_puts(" line=");
        emit8_u8(con8_line_len());
        console_puts(" status=");
        emit8_u8(ipc8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "core8")) {
        (void)core8_check();
        console_puts("core8 ok=");
        emit8_u8(core8_ok());
        console_puts(" faults=");
        emit8_u8(core8_faults());
        console_puts(" mask=");
        emit8_u8(core8_mask());
        console_puts(" slots=");
        emit8_u8(SCHED8_SLOT_COUNT);
        console_puts(" status=");
        emit8_u8(core8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "inv8")) {
        (void)inv8_run();
        console_puts("inv8 ok=");
        emit8_u8(core8_ok());
        console_puts(" faults=");
        emit8_u8(core8_faults());
        console_puts(" status=");
        emit8_u8(core8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "vid8")) {
        (void)vid8_clear(0x07u);
        (void)vid8_set_cursor(0u, 0u);
        (void)vid8_set_palette(2u);
        (void)vid8_put_glyph('K', 0x1Fu);
        console_puts("vid8 rows=");
        emit8_u8(vid8_rows());
        console_puts(" cols=");
        emit8_u8(vid8_cols());
        console_puts(" cursor=");
        emit8_u8(vid8_cursor_row());
        console_puts(",");
        emit8_u8(vid8_cursor_col());
        console_puts(" pal=");
        emit8_u8(vid8_palette_index());
        console_puts(" ch=");
        emit8_u8(vid8_cell(0u, 0u)->ch);
        console_puts(" status=");
        emit8_u8(vid8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "glyph8")) {
        (void)glyph8_set_size(8u, 8u);
        console_puts("glyph8 w=");
        emit8_u8(glyph8_width());
        console_puts(" h=");
        emit8_u8(glyph8_height());
        console_puts(" status=");
        emit8_u8(vid8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "type8")) {
        (void)glyph8_set_size(8u, 8u);
        (void)type8_set_spacing(TYPE8_GAP_DEFAULT, TYPE8_WORD_DEFAULT, TYPE8_LINE_DEFAULT);
        (void)type8_set_origin(TYPE8_ORIGIN_X_DEFAULT, TYPE8_ORIGIN_Y_DEFAULT);
        console_puts("type8 gw=");
        emit8_u8(glyph8_width());
        console_puts(" gh=");
        emit8_u8(glyph8_height());
        console_puts(" gap=");
        emit8_u8(type8_char_gap());
        console_puts(" word=");
        emit8_u8(type8_word_gap());
        console_puts(" line=");
        emit8_u8(type8_line_step());
        console_puts(" origin=");
        emit8_u8(type8_origin_x());
        console_puts(",");
        emit8_u8(type8_origin_y());
        console_puts(" step=");
        emit8_u8(type8_char_step());
        console_puts(" stride=");
        emit8_u8(type8_stride());
        console_puts(" idx=");
        emit8_u8(vid8_cell_index(1u, 2u));
        console_puts(" off=");
        emit8_u8(vid8_cell_offset(1u, 2u));
        console_puts(" status=");
        emit8_u8(vid8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "term8")) {
        uint8_t i;
        (void)term8_set_flags(TERM8_FLAG_WRAP | TERM8_FLAG_SCROLL);
        (void)term8_clear();
        (void)term8_set_level(TERM8_LEVEL_INFO);
        {
            uint8_t width = (uint8_t)(TERM8_COLS - (TERM8_PAD_X * 2u));
            if (width == 0u) {
                width = TERM8_COLS;
            }
            for (i = 0u; i < width; i++) {
                (void)term8_put('A');
            }
        }
        (void)term8_log(TERM8_LEVEL_WARN, 1u);
        console_puts("term8 wrap=");
        emit8_u8((uint8_t)((term8_flags() & TERM8_FLAG_WRAP) != 0u ? 1u : 0u));
        console_puts(" scroll=");
        emit8_u8((uint8_t)((term8_flags() & TERM8_FLAG_SCROLL) != 0u ? 1u : 0u));
        console_puts(" level=");
        emit8_u8(term8_level());
        console_puts(" cursor=");
        emit8_u8(term8_cursor_row());
        console_puts(",");
        emit8_u8(term8_cursor_col());
        console_puts(" wraps=");
        emit8_u8(term8_wraps());
        console_puts(" scrolls=");
        emit8_u8(term8_scrolls());
        console_puts(" ch=");
        emit8_u8(term8_cell(TERM8_PAD_Y, TERM8_PAD_X)->ch);
        console_puts(" status=");
        emit8_u8(term8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "hint8") || starts8(line, "hint8 ")) {
        uint8_t hits = 0;
        uint8_t prefix = 't';
        if (starts8(line, "hint8 ") && line[6] != '\0') {
            prefix = (uint8_t)line[6];
        }
        (void)term8_hint(prefix, &hits);
        (void)term8_hist_push(prefix);
        console_puts("hint8 hits=");
        emit8_u8(hits);
        console_puts(" tag=");
        console_putc((char)term8_tag(term8_level()));
        console_puts(" filter=");
        emit8_u8(term8_filter());
        console_puts(" status=");
        emit8_u8(term8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "filter8")) {
        (void)term8_set_filter(TERM8_LEVEL_INFO);
        console_puts("filter8 min=");
        emit8_u8(term8_filter());
        console_puts(" tags=IWE status=");
        emit8_u8(term8_status());
        console_putc('\n');
        return 0;
    }
    if (eq8(line, "hist8")) {
        console_puts("hist8 count=");
        emit8_u8(term8_hist_count());
        console_puts(" last=");
        emit8_u8(term8_hist_last());
        console_puts(" status=");
        emit8_u8(term8_status());
        console_putc('\n');
        return 0;
    }
    return 1;
}
