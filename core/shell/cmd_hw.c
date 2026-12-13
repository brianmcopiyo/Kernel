#include "internal.h"

int run_net(void) {
    struct net_diag_stats stats;
    if (!net_ready()) {
        shell_emit_flag_puts("Network unavailable.\n");
        return -1;
    }
    uint8_t mac[6];
    uint8_t ip[4];
    net_get_mac(mac);
    net_get_ip(ip);
    shell_emit_flag_puts("mac=");
    static const char hex[] = "0123456789ABCDEF";
    for (int i = 0; i < 6; i++) {
        shell_emit_putc(hex[(mac[i] >> 4) & 0x0F]);
        shell_emit_putc(hex[mac[i] & 0x0F]);
        if (i + 1 < 6) {
            shell_emit_flag_putc(':');
        }
    }
    shell_emit_flag_puts(" ip=");
    for (int i = 0; i < 4; i++) {
        shell_emit_put_dec(ip[i]);
        if (i + 1 < 4) {
            shell_emit_flag_putc('.');
        }
    }
    shell_emit_puts("\n");
    uint8_t gateway[4] = {10, 0, 2, 2};
    if (net_ping(gateway) == 0) {
        shell_emit_flag_puts("ping=");
        shell_emit_puts("ok");
        shell_emit_puts("\n");
    } else {
        shell_emit_flag_puts("ping=");
        shell_emit_puts("fail");
        shell_emit_puts("\n");
        return -1;
    }
    const char probe[] = "store";
    if (net_udp_send(gateway, 49152, 9, probe, sizeof(probe) - 1U) == 0) {
        shell_emit_flag_puts("udp=");
        shell_emit_puts("sent");
        shell_emit_puts("\n");
    }
    net_get_diag_stats(&stats);
    shell_emit_raw_puts("net link=");
    bound64_put_dec((uint64_t)stats.link_up);
    shell_emit_raw_puts(" ring=");
    bound64_put_dec((uint64_t)stats.ring_size);
    shell_emit_raw_puts(" rx=");
    bound64_put_dec(stats.rx_packets);
    shell_emit_raw_puts(" tx=");
    bound64_put_dec(stats.tx_packets);
    shell_emit_raw_puts(" socks=");
    bound64_put_dec(net_get_socket_count());
    shell_emit_raw_puts(" arp=");
    bound64_put_dec(stats.arp_entries);
    shell_emit_raw_putc('\n');
    return 0;
}

int run_bus_command(void) {
    struct bus_diag_info info;
    bus_diag_refresh();
    bus_diag_get(&info);
    shell_emit_raw_puts("bus pci=");
    bound64_put_dec(info.pci_devices);
    shell_emit_raw_puts(" buses=");
    bound64_put_dec(info.pci_buses);
    shell_emit_raw_puts(" acpi=");
    bound64_put_dec((uint64_t)info.acpi_present);
    shell_emit_raw_puts(" tables=");
    bound64_put_dec((uint64_t)info.acpi_tables);
    shell_emit_raw_puts(" scan=");
    bound64_put_dec((uint64_t)info.scan_status);
    shell_emit_raw_putc('\n');
    return 0;
}

int run_time_command(void) {
    struct rtc_wall_time wall;
    uint64_t ticks = pit_get_ticks();
    uint32_t freq = pit_get_frequency();
    rtc_advance_from_pit(ticks, freq);
    rtc_get_wall(&wall);
    shell_emit_raw_puts("time uptime=");
    bound64_put_dec(rtc_uptime_seconds());
    shell_emit_raw_puts(" ticks=");
    bound64_put_dec(ticks);
    shell_emit_raw_puts(" hz=");
    bound64_put_dec((uint64_t)freq);
    shell_emit_raw_puts(" wall=");
    bound64_put_dec((uint64_t)wall.year);
    shell_emit_raw_putc('-');
    bound64_put_dec((uint64_t)wall.month);
    shell_emit_raw_putc('-');
    bound64_put_dec((uint64_t)wall.day);
    shell_emit_raw_putc(' ');
    bound64_put_dec((uint64_t)wall.hour);
    shell_emit_raw_putc(':');
    bound64_put_dec((uint64_t)wall.minute);
    shell_emit_raw_putc(':');
    bound64_put_dec((uint64_t)wall.second);
    shell_emit_raw_putc('\n');
    return 0;
}

int run_status_command(void) {
    shell_emit_raw_puts("status last=");
    bound64_put_dec(shell_last_status < 0 ? 1ULL : (uint64_t)shell_last_status);
    shell_emit_raw_puts(" history=");
    bound64_put_dec((uint64_t)history_count);
    shell_emit_raw_puts(" uptime=");
    bound64_put_dec(rtc_uptime_seconds());
    shell_emit_raw_puts(" net=");
    bound64_put_dec(net_ready() ? 1ULL : 0ULL);
    shell_emit_raw_puts(" pci=");
    bound64_put_dec(bus_diag_pci_count());
    shell_emit_raw_putc('\n');
    return 0;
}

int run_dma_command(void) {
    struct dma_power_stats stats;
    (void)dma_submit(0x1000ULL, 64U, DMA_DIR_TO_DEVICE);
    (void)dma_process();
    (void)dma_set_power_state(PWR_STATE_S0);
    (void)dma_kick_watchdog();
    dma_get_stats(&stats);
    shell_emit_raw_puts("dma ring=");
    bound64_put_dec((uint64_t)dma_ring_depth());
    shell_emit_raw_puts(" xfers=");
    bound64_put_dec(stats.transfers);
    shell_emit_raw_puts(" bytes=");
    bound64_put_dec(stats.bytes);
    shell_emit_raw_puts(" pending=");
    bound64_put_dec(stats.pending);
    shell_emit_raw_puts(" power=");
    bound64_put_dec((uint64_t)stats.power_state);
    shell_emit_raw_puts(" subsys=");
    bound64_put_dec((uint64_t)stats.subsystem_mask);
    shell_emit_raw_puts(" wdog=");
    bound64_put_dec(stats.watchdog_kicks);
    shell_emit_raw_putc('\n');
    (void)audit_record(AUDIT_KIND_DMA, 1U, pit_get_ticks());
    return 0;
}

int run_audit_command(void) {
    uint64_t ticks = pit_get_ticks();
    (void)audit_record(AUDIT_KIND_PRIV, 1U, ticks);
    (void)audit_record(AUDIT_KIND_SYSCALL, 2U, ticks);
    (void)audit_record(AUDIT_KIND_FAULT, 14U, ticks);
    (void)audit_record(AUDIT_KIND_CONFIG, 3U, ticks);
    shell_emit_raw_puts("audit events=");
    bound64_put_dec(audit_count());
    shell_emit_raw_puts(" dropped=");
    bound64_put_dec(audit_dropped());
    shell_emit_raw_puts(" stamp=");
    bound64_put_dec(audit_next_stamp());
    shell_emit_raw_puts(" ticks=");
    bound64_put_dec(ticks);
    shell_emit_raw_putc('\n');
    return 0;
}

int run_ipc_command(void) {
    struct ipc_message msg;
    (void)ipc_channel_open(1U, 8U);
    (void)ipc_send(1U, 10U, 20U, 42U, 0xABCDEFULL);
    (void)ipc_recv(1U, 20U, &msg);
    shell_emit_raw_puts("ipc channels=");
    bound64_put_dec((uint64_t)ipc_channel_count());
    shell_emit_raw_puts(" sent=");
    bound64_put_dec(ipc_sent_count());
    shell_emit_raw_puts(" recv=");
    bound64_put_dec(ipc_received_count());
    shell_emit_raw_puts(" queued=");
    bound64_put_dec(ipc_queued_count());
    shell_emit_raw_puts(" tag=");
    bound64_put_dec((uint64_t)msg.tag);
    shell_emit_raw_putc('\n');
    return 0;
}

int run_sync_command(void) {
    uint32_t mid = 0;
    uint32_t sid = 0;
    uint32_t eid = 0;
    uint32_t bid = 0;
    (void)sync_mutex_create(&mid);
    (void)sync_mutex_acquire(mid, 1U);
    (void)sync_mutex_try(mid, 2U);
    (void)sync_mutex_release(mid, 1U);
    (void)sync_sem_create(1U, &sid);
    (void)sync_sem_wait(sid);
    (void)sync_sem_post(sid);
    (void)sync_event_create(&eid);
    (void)sync_event_raise(eid);
    (void)sync_event_wait(eid);
    (void)sync_barrier_create(2U, &bid);
    (void)sync_barrier_arrive(bid);
    (void)sync_barrier_arrive(bid);
    shell_emit_raw_puts("sync mutex-contend=");
    bound64_put_dec(sync_mutex_contention_total());
    shell_emit_raw_puts(" sem-waits=");
    bound64_put_dec(sync_sem_wait_total());
    shell_emit_raw_puts(" event-raises=");
    bound64_put_dec(sync_event_raise_total());
    shell_emit_raw_puts(" barrier-rel=");
    bound64_put_dec(sync_barrier_release_total());
    shell_emit_raw_putc('\n');
    return 0;
}

int run_drv_command(void) {
    struct console_session session;
    const struct devreg_entry *entry;
    (void)devreg_open("console");
    (void)devreg_note_write("console", 16ULL);
    (void)console_session_note_key();
    (void)console_session_note_line();
    console_session_get(&session);
    entry = devreg_get(0);
    shell_emit_raw_puts("drv count=");
    bound64_put_dec((uint64_t)devreg_count());
    shell_emit_raw_puts(" name=");
    shell_emit_raw_puts(entry ? entry->name : "-");
    shell_emit_raw_puts(" opens=");
    bound64_put_dec(entry ? entry->opens : 0ULL);
    shell_emit_raw_puts(" echo=");
    bound64_put_dec((uint64_t)session.echo);
    shell_emit_raw_puts(" lines=");
    bound64_put_dec(session.lines);
    shell_emit_raw_puts(" keys=");
    bound64_put_dec(session.keystrokes);
    shell_emit_raw_putc('\n');
    return 0;
}

int run_coreinv_command(void) {
    (void)coreinv_check();
    shell_emit_raw_puts("coreinv ok=");
    bound64_put_dec((uint64_t)coreinv_ok());
    shell_emit_raw_puts(" faults=");
    bound64_put_dec((uint64_t)coreinv_faults());
    shell_emit_raw_puts(" mask=");
    bound64_put_dec((uint64_t)coreinv_mask());
    shell_emit_raw_puts(" tasks=");
    bound64_put_dec((uint64_t)SCHED_TASK_COUNT);
    shell_emit_raw_puts(" status=");
    bound64_put_dec((uint64_t)coreinv_status());
    shell_emit_raw_putc('\n');
    return 0;
}

int run_inv_command(void) {
    (void)inv_run();
    shell_emit_raw_puts("inv ok=");
    bound64_put_dec((uint64_t)coreinv_ok());
    shell_emit_raw_puts(" faults=");
    bound64_put_dec((uint64_t)coreinv_faults());
    shell_emit_raw_puts(" status=");
    bound64_put_dec((uint64_t)coreinv_status());
    shell_emit_raw_putc('\n');
    return 0;
}

int run_con_command(void) {
    const struct condiag_state *st;
    condiag_note_capture(shell_is_capturing() ? 1U : 0U);
    condiag_note_edit(0U);
    (void)console_session_note_line();
    st = condiag_get();
    shell_emit_raw_puts("con echo=");
    bound64_put_dec((uint64_t)(st ? st->echo : 0U));
    shell_emit_raw_puts(" cols=");
    bound64_put_dec((uint64_t)(st ? st->cols : 0U));
    shell_emit_raw_puts(" rows=");
    bound64_put_dec((uint64_t)(st ? st->rows : 0U));
    shell_emit_raw_puts(" ansi=");
    bound64_put_dec((uint64_t)(st ? st->ansi : 0U));
    shell_emit_raw_puts(" color=");
    bound64_put_dec((uint64_t)(st ? st->color : 0U));
    shell_emit_raw_puts(" capture=");
    bound64_put_dec((uint64_t)(st ? st->capture : 0U));
    shell_emit_raw_puts(" scroll=");
    bound64_put_dec((uint64_t)(st ? st->scrollback : 0U));
    shell_emit_raw_puts(" pitch=");
    bound64_put_dec((uint64_t)(st ? st->gpu_pitch : 0U));
    shell_emit_raw_puts(" bpp=");
    bound64_put_dec((uint64_t)(st ? st->gpu_bpp : 0U));
    shell_emit_raw_puts(" frames=");
    bound64_put_dec(st ? st->gpu_frames : 0ULL);
    shell_emit_raw_puts(" gap=");
    bound64_put_dec(st ? st->cell_gap : 0ULL);
    shell_emit_raw_puts(" word=");
    bound64_put_dec(st ? st->cell_word : 0ULL);
    shell_emit_raw_puts(" lead=");
    bound64_put_dec(st ? st->cell_lead : 0ULL);
    shell_emit_raw_puts(" adv=");
    bound64_put_dec(st ? st->cell_adv : 0ULL);
    shell_emit_raw_puts(" margin=");
    bound64_put_dec(st ? st->margin_left : 0ULL);
    shell_emit_raw_puts(",");
    bound64_put_dec(st ? st->margin_top : 0ULL);
    shell_emit_raw_puts(" status=");
    bound64_put_dec((uint64_t)(st ? st->status : 1U));
    shell_emit_raw_putc('\n');
    return 0;
}

int run_type_command(void) {
    const struct textmetric_state *st;
    (void)textmetric_set_glyph(8ULL, 8ULL);
    (void)textmetric_set_spacing(TEXTMETRIC_GAP_DEFAULT, TEXTMETRIC_WORD_DEFAULT, TEXTMETRIC_LEAD_DEFAULT);
    (void)textmetric_set_margins(TEXTMETRIC_MARGIN_DEFAULT, TEXTMETRIC_MARGIN_DEFAULT,
                                 TEXTMETRIC_MARGIN_DEFAULT, TEXTMETRIC_MARGIN_DEFAULT);
    st = textmetric_get();
    shell_emit_raw_puts("type gw=");
    bound64_put_dec(st ? st->glyph_w : 0ULL);
    shell_emit_raw_puts(" gh=");
    bound64_put_dec(st ? st->glyph_h : 0ULL);
    shell_emit_raw_puts(" adv=");
    bound64_put_dec(st ? st->char_adv : 0ULL);
    shell_emit_raw_puts(" gap=");
    bound64_put_dec(st ? st->char_gap : 0ULL);
    shell_emit_raw_puts(" word=");
    bound64_put_dec(st ? st->word_gap : 0ULL);
    shell_emit_raw_puts(" lead=");
    bound64_put_dec(st ? st->line_leading : 0ULL);
    shell_emit_raw_puts(" margin=");
    bound64_put_dec(st ? st->margin_left : 0ULL);
    shell_emit_raw_puts(",");
    bound64_put_dec(st ? st->margin_top : 0ULL);
    shell_emit_raw_puts(",");
    bound64_put_dec(st ? st->margin_right : 0ULL);
    shell_emit_raw_puts(",");
    bound64_put_dec(st ? st->margin_bottom : 0ULL);
    shell_emit_raw_puts(" wrap=");
    bound64_put_dec(st ? st->wrap_width : 0ULL);
    shell_emit_raw_puts(",");
    bound64_put_dec(st ? st->wrap_height : 0ULL);
    shell_emit_raw_puts(" pitch=");
    bound64_put_dec(st ? st->pitch : 0ULL);
    shell_emit_raw_puts(" off=");
    bound64_put_dec(textmetric_pixel_offset(2ULL, 1ULL));
    shell_emit_raw_puts(" status=");
    bound64_put_dec((uint64_t)(st ? st->status : 1U));
    shell_emit_raw_putc('\n');
    return 0;
}

int run_term_command(void) {
    uint32_t i;
    const struct termout_state *st;
    (void)termout_set_flags(TERMOUT_FLAG_WRAP | TERMOUT_FLAG_SCROLL | TERMOUT_FLAG_ANSI);
    (void)termout_set_color(7U, 0U);
    (void)termout_clear();
    {
        uint32_t width = (uint32_t)(TERMOUT_COLS - (TERMOUT_PAD_X * 2U));
        if (width == 0U) {
            width = TERMOUT_COLS;
        }
        for (i = 0U; i < width; i++) {
            (void)termout_put('T');
        }
    }
    termout_refresh();
    st = termout_get();
    shell_emit_raw_puts("term wrap=");
    bound64_put_dec((uint64_t)((st && (st->flags & TERMOUT_FLAG_WRAP)) ? 1U : 0U));
    shell_emit_raw_puts(" scroll=");
    bound64_put_dec((uint64_t)((st && (st->flags & TERMOUT_FLAG_SCROLL)) ? 1U : 0U));
    shell_emit_raw_puts(" ansi=");
    bound64_put_dec((uint64_t)(st ? st->ansi : 0U));
    shell_emit_raw_puts(" dirty=");
    bound64_put_dec((uint64_t)(st ? st->dirty_rows : 0U));
    shell_emit_raw_puts(" wraps=");
    bound64_put_dec((uint64_t)(st ? st->wraps : 0U));
    shell_emit_raw_puts(" scrollback=");
    bound64_put_dec((uint64_t)(st ? st->scrollback_lines : 0U));
    shell_emit_raw_puts(" off=");
    bound64_put_dec(termout_pixel_offset(2ULL, 1ULL));
    shell_emit_raw_puts(" ch=");
    bound64_put_dec((uint64_t)(termout_cell(TERMOUT_PAD_Y, TERMOUT_PAD_X)
                                   ? termout_cell(TERMOUT_PAD_Y, TERMOUT_PAD_X)->ch
                                   : 0U));
    shell_emit_raw_puts(" status=");
    bound64_put_dec((uint64_t)(st ? st->status : 1U));
    shell_emit_raw_putc('\n');
    return 0;
}

int run_klog_command(void) {
    const struct klog_state *st;
    const struct klog_entry *entry;
    (void)klog_write(KLOG_LEVEL_INFO, 1U, "shell");
    (void)klog_write(KLOG_LEVEL_WARN, 2U, "term");
    st = klog_get_state();
    entry = klog_get(klog_count() > 0U ? (uint32_t)(klog_count() - 1U) : 0U);
    shell_emit_raw_puts("klog count=");
    bound64_put_dec((uint64_t)(st ? st->count : 0U));
    shell_emit_raw_puts(" dropped=");
    bound64_put_dec((uint64_t)(st ? st->dropped : 0U));
    shell_emit_raw_puts(" seq=");
    bound64_put_dec((uint64_t)(st ? st->sequence : 0U));
    shell_emit_raw_puts(" level=");
    bound64_put_dec((uint64_t)(st ? st->last_level : 0U));
    shell_emit_raw_puts(" uptime=");
    bound64_put_dec(entry ? entry->uptime_sec : 0ULL);
    shell_emit_raw_puts(" ticks=");
    bound64_put_dec(entry ? entry->pit_ticks : 0ULL);
    shell_emit_raw_puts(" wall=");
    bound64_put_dec(entry ? (uint64_t)entry->hour : 0ULL);
    shell_emit_raw_puts(":");
    bound64_put_dec(entry ? (uint64_t)entry->minute : 0ULL);
    shell_emit_raw_puts(":");
    bound64_put_dec(entry ? (uint64_t)entry->second : 0ULL);
    shell_emit_raw_puts(" tag=");
    shell_emit_raw_puts(entry && entry->tag[0] != '\0' ? entry->tag : "-");
    shell_emit_raw_puts(" status=");
    bound64_put_dec((uint64_t)(st ? st->status : 1U));
    shell_emit_raw_putc('\n');
    return 0;
}

void shell_suggest_commands(const char *cmd) {
    size_t shown = 0;
    size_t i;
    if (cmd == 0 || cmd[0] == '\0') {
        return;
    }
    shell_set_color_role(COLOR_WARN);
    shell_emit_puts("suggestions:");
    shell_reset_color_role();
    for (i = 0; i < shell_command_count && shown < 5U; i++) {
        if (str_starts_with(shell_command_names[i], cmd) ||
            (cmd[0] != '\0' && shell_command_names[i][0] == cmd[0])) {
            shell_emit_puts(" ");
            shell_set_color_role(COLOR_COMMAND);
            shell_emit_puts(shell_command_names[i]);
            shell_reset_color_role();
            shown++;
        }
    }
    if (shown == 0U) {
        shell_emit_puts(" none");
    }
    shell_emit_puts("\n");
}

int run_store(const char *arg) {
    while (arg != 0 && *arg == ' ') {
        arg++;
    }
    if (arg == 0 || arg[0] == '\0') {
        store_set_session_active(1);
        return 0;
    }
    return store_execute_command(arg);
}

int run_app(const char *arg) {
    char name[32];
    const char *rest = next_token(arg, name, sizeof(name));
    if (name[0] == '\0') {
        shell_emit_flag_puts("Usage: app <name>\n");
        return -1;
    }
    if (store_launch_registered_app(name, rest) != 0) {
        shell_emit_flag_puts("App not found: ");
        shell_emit_puts(name);
        shell_emit_puts("\n");
        return -1;
    }
    return 0;
}
