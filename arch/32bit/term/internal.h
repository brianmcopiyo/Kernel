#ifndef ARCH_32BIT_TERM_INTERNAL_H
#define ARCH_32BIT_TERM_INTERNAL_H

#include "../term.h"
#include "../priv.h"
#include "../ipc.h"
#include "../video.h"

extern struct term32_cell term32_buf[TERM32_CELLS];
extern uint8_t term32_dirty[TERM32_ROWS];
extern struct term32_log_entry term32_log_ring[TERM32_LOG_CAP];
extern struct term32_state term32_st;

int term32_priv_ok(void);
void term32_mark_dirty(uint32_t row);
void term32_mark(uint32_t row, uint32_t col, uint32_t ch, uint32_t attr);
void term32_scroll_up(void);
uint32_t term32_left(void);
uint32_t term32_right(void);
uint32_t term32_top(void);
void term32_home(void);
void term32_newline(void);

#endif
