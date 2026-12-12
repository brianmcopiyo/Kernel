#ifndef ARCH_16BIT_PRIV_H
#define ARCH_16BIT_PRIV_H

#include <stdint.h>
#include "width.h"

#define PRIV16_SUPERVISOR 0U
#define PRIV16_USER 1U

#define PRIV16_SERVICE_VECTOR 0x21U

#define PRIV16_SYSCALL_NOP 0U
#define PRIV16_SYSCALL_GETTIER 1U
#define PRIV16_SYSCALL_FARCHECK 2U
#define PRIV16_SYSCALL_READSEG 3U

#define PRIV16_STATUS_OK 0U
#define PRIV16_STATUS_DENIED 1U
#define PRIV16_STATUS_BADNUM 2U
#define PRIV16_STATUS_BADSEG 3U

void priv16_init(void);
uint16_t priv16_tier(void);
void priv16_enter_user(void);
void priv16_enter_supervisor(void);
int priv16_is_user(void);
int priv16_segment_allowed(uint16_t segment, uint16_t offset);
int priv16_service_vector_ok(void);
uint16_t priv16_syscall(uint16_t number, uint16_t arg0, uint16_t arg1);
uint16_t priv16_last_number(void);
uint16_t priv16_last_status(void);
uint16_t priv16_syscall_count(void);
int priv16_self_test(void);

#endif
