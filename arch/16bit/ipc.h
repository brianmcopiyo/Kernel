#ifndef ARCH_16BIT_IPC_H
#define ARCH_16BIT_IPC_H

#include <stdint.h>
#include "width.h"

#define IPC16_SLOT_CAP 4U
#define IPC16_PAYLOAD_MAX 16U
#define IPC16_ADDR_LIMIT 0xFFFFFU

#define IPC16_STATUS_OK 0U
#define IPC16_STATUS_FULL 1U
#define IPC16_STATUS_EMPTY 2U
#define IPC16_STATUS_DENIED 3U
#define IPC16_STATUS_RANGE 4U

#define SYNC16_FREE 0U
#define SYNC16_HELD 1U

#define TTY16_MODE_RAW 0U
#define TTY16_MODE_COOKED 1U
#define TTY16_ECHO_OFF 0U
#define TTY16_ECHO_ON 1U

struct ipc16_slot {
    uint16_t sender;
    uint16_t receiver;
    uint16_t code;
    uint16_t length;
    uint8_t used;
    uint8_t data[IPC16_PAYLOAD_MAX];
};

void ipc16_init(void);
uint16_t ipc16_depth(void);
uint16_t ipc16_count(void);
uint16_t ipc16_status(void);
int ipc16_range_ok(uint16_t segment, uint16_t offset, uint16_t length);
int ipc16_send(uint16_t sender, uint16_t receiver, uint16_t code, uint16_t length);
int ipc16_recv(uint16_t receiver, struct ipc16_slot *out);
uint16_t sync16_mutex_held(void);
uint16_t sync16_mutex_owner(void);
uint16_t sync16_mutex_contention(void);
uint16_t sync16_sem_count(void);
uint16_t sync16_sem_waiters(void);
int sync16_mutex_acquire(uint16_t owner);
int sync16_mutex_release(uint16_t owner);
int sync16_sem_post(void);
int sync16_sem_wait(void);
uint16_t tty16_mode(void);
uint16_t tty16_echo(void);
uint16_t tty16_cols(void);
int tty16_set_mode(uint16_t mode);
int tty16_set_echo(uint16_t on);
int tty16_set_cols(uint16_t cols);
int ipc16_self_test(void);

#endif
