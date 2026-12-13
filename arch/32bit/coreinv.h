#ifndef ARCH_32BIT_COREINV_H
#define ARCH_32BIT_COREINV_H

#include <stdint.h>
#include "width.h"

#define CORE32_STATUS_OK 0U
#define CORE32_STATUS_FAULT 1U
#define CORE32_STATUS_DENIED 2U

#define CORE32_BIT_PAGE 0x0001U
#define CORE32_BIT_GATE 0x0002U
#define CORE32_BIT_SCHED 0x0004U
#define CORE32_BIT_PRIV 0x0008U
#define CORE32_BIT_BLK 0x0010U
#define CORE32_BIT_NET 0x0020U
#define CORE32_BIT_DMA 0x0040U
#define CORE32_BIT_IPC 0x0080U

void core32_init(void);
uint32_t core32_status(void);
uint32_t core32_faults(void);
uint32_t core32_mask(void);
uint32_t core32_ok(void);
int core32_check(void);
int inv32_run(void);
int core32_self_test(void);

#endif
