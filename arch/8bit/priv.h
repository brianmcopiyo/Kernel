#ifndef ARCH_8BIT_PRIV_H
#define ARCH_8BIT_PRIV_H

#include <stdint.h>
#include "width.h"

#define PRIV8_KERNEL 0U
#define PRIV8_USER 1U

#define PRIV8_SYSCALL_NOP 0U
#define PRIV8_SYSCALL_GETMODE 1U
#define PRIV8_SYSCALL_YIELD 2U
#define PRIV8_SYSCALL_READ_PORT 3U
#define PRIV8_SYSCALL_WRITE_PORT 4U

#define PRIV8_STATUS_OK 0U
#define PRIV8_STATUS_DENIED 1U
#define PRIV8_STATUS_BADNUM 2U
#define PRIV8_STATUS_BADARG 3U

#define PRIV8_USER_PORT_MIN 0x10U
#define PRIV8_USER_BANK_MAX 0x03U

void priv8_init(void);
uint8_t priv8_mode(void);
void priv8_enter_user(void);
void priv8_enter_kernel(void);
int priv8_is_user(void);
int priv8_port_allowed(uint8_t port);
int priv8_bank_allowed(uint8_t bank);
int priv8_zero_page_allowed(uint8_t offset);
uint8_t priv8_syscall(uint8_t number, uint8_t arg);
uint8_t priv8_last_number(void);
uint8_t priv8_last_arg(void);
uint8_t priv8_last_status(void);
uint8_t priv8_syscall_count(void);
int priv8_self_test(void);

#endif
