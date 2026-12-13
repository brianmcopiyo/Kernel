#ifndef ARCH_8BIT_KERNEL8_INTERNAL_H
#define ARCH_8BIT_KERNEL8_INTERNAL_H

#include "../width.h"
#include "../irq.h"
#include "../sched.h"
#include "../priv.h"
#include "../blk.h"
#include "../net.h"
#include "../audit.h"
#include "../ipc.h"
#include "../coreinv.h"
#include "../video.h"
#include "../term.h"
#include "../../variant.h"
#include "../../../core/shell.h"
#include "../../../drivers/serial/uart16550.h"
#include "../../../drivers/console/console.h"
#include "../../../mm/runtime.h"
#include <stddef.h>

extern uint8_t g_reg8_accum;
extern uint8_t g_reg8_bank;
extern uint8_t g_reg8_sp;
extern uint8_t g_reg8_flags;
extern uint8_t g_ram8[256];
extern char g_line8[128];
extern size_t g_len8;
extern int g_store8_session;

int eq8(const char *a, const char *b);
int starts8(const char *s, const char *p);
void emit8_u8(uint8_t v);
void print_ident8(void);
void init8_state(void);
int auth8_execute(const char *line);
int store8_execute(const char *line);
int parse8_u16(const char *s, uint16_t *out);
int builtin8_dispatch(const char *line);
int cmd8_sys(const char *line);
int cmd8_hw(const char *line);

#endif
