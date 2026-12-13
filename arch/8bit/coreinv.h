#ifndef ARCH_8BIT_COREINV_H
#define ARCH_8BIT_COREINV_H

#include <stdint.h>
#include "width.h"

#define CORE8_STATUS_OK 0U
#define CORE8_STATUS_FAULT 1U
#define CORE8_STATUS_DENIED 2U

#define CORE8_BIT_BANK 0x01U
#define CORE8_BIT_IRQ 0x02U
#define CORE8_BIT_SCHED 0x04U
#define CORE8_BIT_PRIV 0x08U
#define CORE8_BIT_BLK 0x10U
#define CORE8_BIT_NET 0x20U
#define CORE8_BIT_AUDIT 0x40U
#define CORE8_BIT_IPC 0x80U

void core8_init(void);
uint8_t core8_status(void);
uint8_t core8_faults(void);
uint8_t core8_mask(void);
uint8_t core8_ok(void);
int core8_check(void);
int inv8_run(void);
int core8_self_test(void);

#endif
