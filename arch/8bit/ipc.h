#ifndef ARCH_8BIT_IPC_H
#define ARCH_8BIT_IPC_H

#include <stdint.h>
#include "width.h"

#define IPC8_MAILBOX_CAP 1U
#define IPC8_STATUS_OK 0U
#define IPC8_STATUS_EMPTY 1U
#define IPC8_STATUS_FULL 2U
#define IPC8_STATUS_DENIED 3U
#define IPC8_STATUS_HELD 4U

#define SYNC8_FREE 0U
#define SYNC8_HELD 1U

#define CON8_ECHO_OFF 0U
#define CON8_ECHO_ON 1U
#define CON8_VERB_QUIET 0U
#define CON8_VERB_NORMAL 1U
#define CON8_VERB_LOUD 2U
#define CON8_LINE_CAP 255U

void ipc8_init(void);
uint8_t ipc8_mailbox(void);
uint8_t ipc8_signal(void);
uint8_t ipc8_status(void);
int ipc8_post(uint8_t value);
int ipc8_take(uint8_t *out);
int ipc8_signal_raise(void);
int ipc8_signal_clear(void);
int ipc8_wait(void);
uint8_t ipc8_waiter(void);

uint8_t sync8_owner(void);
uint8_t sync8_held(void);
uint8_t sync8_contention(void);
int sync8_try_lock(uint8_t owner);
int sync8_unlock(uint8_t owner);
int sync8_wait_lock(uint8_t owner);
uint8_t sync8_waiter(void);

uint8_t con8_echo(void);
uint8_t con8_verbosity(void);
uint8_t con8_line_len(void);
int con8_set_echo(uint8_t on);
int con8_set_verbosity(uint8_t level);
int con8_put(uint8_t ch);
int ipc8_self_test(void);

#endif
