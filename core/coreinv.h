#ifndef CORE_COREINV_H
#define CORE_COREINV_H

#include <stdint.h>

#define COREINV_STATUS_OK 0U
#define COREINV_STATUS_FAULT 1U
#define COREINV_STATUS_DENIED 2U

#define COREINV_BIT_SCHED 0x0001U
#define COREINV_BIT_SYSCALL 0x0002U
#define COREINV_BIT_BLOCK 0x0004U
#define COREINV_BIT_NET 0x0008U
#define COREINV_BIT_DMA 0x0010U
#define COREINV_BIT_AUDIT 0x0020U
#define COREINV_BIT_IPC 0x0040U
#define COREINV_BIT_DRV 0x0080U

void coreinv_init(void);
uint32_t coreinv_status(void);
uint32_t coreinv_faults(void);
uint32_t coreinv_mask(void);
uint32_t coreinv_ok(void);
int coreinv_check(void);
int inv_run(void);
int coreinv_self_test(void);

#endif
