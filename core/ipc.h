#ifndef CORE_IPC_H
#define CORE_IPC_H

#include <stdint.h>

#define IPC_CHANNEL_CAP 16U
#define IPC_QUEUE_CAP 32U

#define IPC_STATUS_OK 0
#define IPC_STATUS_FULL -1
#define IPC_STATUS_EMPTY -2
#define IPC_STATUS_BADCH -3

struct ipc_message {
    uint64_t sequence;
    uint32_t channel;
    uint32_t sender;
    uint32_t receiver;
    uint32_t tag;
    uint64_t payload;
    uint8_t used;
};

struct ipc_channel {
    uint8_t used;
    uint32_t id;
    uint32_t depth;
    uint32_t queued;
    uint64_t sent;
    uint64_t received;
};

void ipc_init(void);
uint32_t ipc_channel_count(void);
uint64_t ipc_sent_count(void);
uint64_t ipc_received_count(void);
uint64_t ipc_queued_count(void);
int ipc_channel_open(uint32_t id, uint32_t depth);
int ipc_send(uint32_t channel, uint32_t sender, uint32_t receiver, uint32_t tag, uint64_t payload);
int ipc_recv(uint32_t channel, uint32_t receiver, struct ipc_message *out);
const struct ipc_channel *ipc_channel_get(uint32_t index);
int ipc_drop_sender(uint32_t sender);
int ipc_self_test(void);

#endif
