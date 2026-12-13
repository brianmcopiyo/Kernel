#ifndef ARCH_16BIT_KERNEL16_INTERNAL_H
#define ARCH_16BIT_KERNEL16_INTERNAL_H

#include "../width.h"
#include "../interrupt.h"
#include "../sched.h"
#include "../priv.h"
#include "../blk.h"
#include "../net.h"
#include "../dma.h"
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

extern uint16_t g_reg16_ax;
extern uint16_t g_reg16_cs;
extern uint16_t g_reg16_ip;
extern uint16_t g_reg16_ds;
extern uint16_t g_reg16_si;
extern uint16_t g_reg16_sp;
extern char g_line16[128];
extern size_t g_len16;
extern int g_store16_session;

int eq16(const char *a, const char *b);
int starts16(const char *s, const char *p);
void print_ident16(void);
void init16_state(void);
int auth16_execute(const char *line);
int store16_execute(const char *line);
int parse16_u32(const char *s, uint32_t *out);
int builtin16_dispatch(const char *line);
int cmd16_sys(const char *line);
int cmd16_hw(const char *line);

#endif
