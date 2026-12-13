#ifndef ARCH_16BIT_COREINV_H
#define ARCH_16BIT_COREINV_H

#include <stdint.h>
#include "width.h"

#define CORE16_STATUS_OK 0U
#define CORE16_STATUS_FAULT 1U
#define CORE16_STATUS_DENIED 2U

#define CORE16_BIT_SEG 0x0001U
#define CORE16_BIT_IVT 0x0002U
#define CORE16_BIT_SCHED 0x0004U
#define CORE16_BIT_PRIV 0x0008U
#define CORE16_BIT_BLK 0x0010U
#define CORE16_BIT_NET 0x0020U
#define CORE16_BIT_DMA 0x0040U
#define CORE16_BIT_IPC 0x0080U

void core16_init(void);
uint16_t core16_status(void);
uint16_t core16_faults(void);
uint16_t core16_mask(void);
uint16_t core16_ok(void);
int core16_check(void);
int inv16_run(void);
int core16_self_test(void);

#endif
