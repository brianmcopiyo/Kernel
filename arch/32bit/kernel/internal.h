#ifndef ARCH_32BIT_KERNEL32_INTERNAL_H
#define ARCH_32BIT_KERNEL32_INTERNAL_H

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
#include "../gui.h"
#include "../../variant.h"
#include "../../../core/shell.h"
#include "../../../drivers/serial/uart16550.h"
#include "../../../drivers/console/console.h"
#include "../../../drivers/gpu/framebuffer.h"
#include "../../../boot/requests.h"
#include "../../../mm/runtime.h"
#include <stddef.h>

extern uint32_t g_reg32_cr3;
extern uint32_t g_reg32_esp;
extern uint64_t g_desc32_code;
extern uint64_t g_desc32_data;
extern char g_line32[128];
extern size_t g_len32;
extern int g_store32_session;

int eq32(const char *a, const char *b);
int starts32(const char *s, const char *p);
void print_ident32(void);
void put_hex32(uint32_t value);
void init32_state(void);
int auth32_execute(const char *line);
int store32_execute(const char *line);
int parse32_u32(const char *s, uint32_t *out);
int builtin32_dispatch(const char *line);
int cmd32_sys(const char *line);
int cmd32_hw(const char *line);

#endif
