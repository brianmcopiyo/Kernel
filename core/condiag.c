#include "condiag.h"
#include "gpu.h"
#include "textmetric.h"
#include "../drivers/devreg.h"

static struct condiag_state condiag_cur;

void condiag_init(void) {
    condiag_cur.echo = 1U;
    condiag_cur.verbosity = 1U;
    condiag_cur.cols = 80U;
    condiag_cur.rows = 25U;
    condiag_cur.lines = 0;
    condiag_cur.keystrokes = 0;
    condiag_cur.ansi = 1U;
    condiag_cur.color = 1U;
    condiag_cur.capture = 0U;
    condiag_cur.redirect = 0U;
    condiag_cur.scrollback = 0U;
    condiag_cur.edit_len = 0U;
    condiag_cur.gpu_index = 0U;
    condiag_cur.gpu_width = 0U;
    condiag_cur.gpu_height = 0U;
    condiag_cur.gpu_pitch = 0U;
    condiag_cur.gpu_bpp = 0U;
    condiag_cur.gpu_frames = 0;
    condiag_cur.cell_gap = TEXTMETRIC_GAP_DEFAULT;
    condiag_cur.cell_word = TEXTMETRIC_WORD_DEFAULT;
    condiag_cur.cell_lead = TEXTMETRIC_LEAD_DEFAULT;
    condiag_cur.cell_adv = 8ULL + TEXTMETRIC_GAP_DEFAULT;
    condiag_cur.margin_left = TEXTMETRIC_MARGIN_DEFAULT;
    condiag_cur.margin_top = TEXTMETRIC_MARGIN_DEFAULT;
    condiag_cur.status = CONDIAG_STATUS_OK;
    condiag_refresh();
}

void condiag_refresh(void) {
    struct console_session session;
    const gpu_device_t *gpu;
    console_session_get(&session);
    condiag_cur.echo = session.echo;
    condiag_cur.verbosity = session.verbosity;
    condiag_cur.cols = session.cols;
    condiag_cur.rows = session.rows;
    condiag_cur.lines = session.lines;
    condiag_cur.keystrokes = session.keystrokes;
    condiag_cur.gpu_index = gpu_active_index();
    gpu = gpu_get_device(condiag_cur.gpu_index);
    if (gpu) {
        condiag_cur.gpu_width = gpu->width;
        condiag_cur.gpu_height = gpu->height;
        condiag_cur.gpu_pitch = gpu->pitch;
        condiag_cur.gpu_bpp = gpu->bpp;
        condiag_cur.gpu_frames = gpu->frames_rendered;
    }
    condiag_cur.cell_gap = textmetric_char_gap();
    condiag_cur.cell_word = textmetric_word_gap();
    condiag_cur.cell_lead = textmetric_line_leading();
    condiag_cur.cell_adv = textmetric_char_adv();
    condiag_cur.margin_left = textmetric_margin_left();
    condiag_cur.margin_top = textmetric_margin_top();
    if (condiag_cur.cols == 0U || condiag_cur.rows == 0U) {
        condiag_cur.status = CONDIAG_STATUS_FAULT;
    } else {
        condiag_cur.status = CONDIAG_STATUS_OK;
    }
}

void condiag_note_ansi(uint32_t enabled) {
    condiag_cur.ansi = enabled ? 1U : 0U;
}

void condiag_note_color(uint32_t enabled) {
    condiag_cur.color = enabled ? 1U : 0U;
}

void condiag_note_capture(uint32_t on) {
    condiag_cur.capture = on ? 1U : 0U;
    if (on) {
        condiag_note_ansi(0U);
        condiag_note_color(0U);
    } else {
        condiag_note_ansi(1U);
        condiag_note_color(1U);
    }
}

void condiag_note_redirect(uint32_t on) {
    condiag_cur.redirect = on ? 1U : 0U;
    if (on) {
        condiag_note_capture(1U);
    }
}

void condiag_note_scroll(void) {
    condiag_cur.scrollback = condiag_cur.scrollback + 1U;
}

void condiag_note_edit(uint32_t length) {
    condiag_cur.edit_len = length;
}

const struct condiag_state *condiag_get(void) {
    condiag_refresh();
    return &condiag_cur;
}

uint32_t condiag_status(void) {
    return condiag_cur.status;
}

int condiag_self_test(void) {
    const struct condiag_state *st;
    condiag_init();
    (void)console_session_set_echo(1U);
    (void)console_session_note_line();
    condiag_note_edit(4U);
    condiag_note_scroll();
    st = condiag_get();
    if (!st || st->echo != 1U || st->edit_len != 4U || st->scrollback == 0U) {
        return -1;
    }
    if (st->status != CONDIAG_STATUS_OK) {
        return -1;
    }
    return 0;
}
