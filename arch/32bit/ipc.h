#ifndef ARCH_32BIT_IPC_H
#define ARCH_32BIT_IPC_H

#include <stdint.h>
#include "width.h"

#define IPC32_RING_CAP 8U
#define DRV32_SLOT_CAP 8U
#define DRV32_NAME_LEN 12U

#define IPC32_STATUS_OK 0U
#define IPC32_STATUS_FULL 1U
#define IPC32_STATUS_EMPTY 2U
#define IPC32_STATUS_DENIED 3U

#define SYNC32_FREE 0U
#define SYNC32_HELD 1U

struct ipc32_message {
    uint32_t sequence;
    uint32_t producer;
    uint32_t consumer;
    uint32_t tag;
    uint8_t used;
};

struct drv32_slot {
    char name[DRV32_NAME_LEN];
    uint8_t used;
    uint8_t kind;
    uint32_t major;
    uint32_t minor;
    uint32_t opens;
};

void ipc32_init(void);
uint32_t ipc32_depth(void);
uint32_t ipc32_count(void);
uint32_t ipc32_sequence(void);
uint32_t ipc32_status(void);
int ipc32_post(uint32_t producer, uint32_t consumer, uint32_t tag);
int ipc32_take(uint32_t consumer, struct ipc32_message *out);

uint32_t sync32_mutex_held(void);
uint32_t sync32_mutex_owner(void);
uint32_t sync32_mutex_contention(void);
uint32_t sync32_mutex_waiters(void);
uint32_t sync32_sem_count(void);
uint32_t sync32_sem_waiters(void);
int sync32_mutex_acquire(uint32_t owner);
int sync32_mutex_try(uint32_t owner);
int sync32_mutex_release(uint32_t owner);
int sync32_orphan_release(uint32_t owner);
int sync32_sem_post(void);
int sync32_sem_wait(void);

uint32_t drv32_count(void);
int drv32_register(const char *name, uint8_t kind, uint32_t major, uint32_t minor);
int drv32_open(const char *name);
const struct drv32_slot *drv32_get(uint32_t index);
int ipc32_self_test(void);

#endif
