#ifndef CORE_CONDIAG_H
#define CORE_CONDIAG_H

#include <stdint.h>

#define CONDIAG_STATUS_OK 0U
#define CONDIAG_STATUS_FAULT 1U

struct condiag_state {
    uint32_t echo;
    uint32_t verbosity;
    uint32_t cols;
    uint32_t rows;
    uint64_t lines;
    uint64_t keystrokes;
    uint32_t ansi;
    uint32_t color;
    uint32_t capture;
    uint32_t redirect;
    uint32_t scrollback;
    uint32_t edit_len;
    uint32_t gpu_index;
    uint32_t gpu_width;
    uint32_t gpu_height;
    uint32_t gpu_pitch;
    uint32_t gpu_bpp;
    uint64_t gpu_frames;
    uint64_t cell_gap;
    uint64_t cell_word;
    uint64_t cell_lead;
    uint64_t cell_adv;
    uint64_t margin_left;
    uint64_t margin_top;
    uint32_t status;
};

void condiag_init(void);
void condiag_refresh(void);
void condiag_note_ansi(uint32_t enabled);
void condiag_note_color(uint32_t enabled);
void condiag_note_capture(uint32_t on);
void condiag_note_redirect(uint32_t on);
void condiag_note_scroll(void);
void condiag_note_edit(uint32_t length);
const struct condiag_state *condiag_get(void);
uint32_t condiag_status(void);
int condiag_self_test(void);

#endif
