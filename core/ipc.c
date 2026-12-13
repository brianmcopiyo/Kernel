#include "ipc.h"

static struct ipc_channel ipc_channels[IPC_CHANNEL_CAP];
static struct ipc_message ipc_queue[IPC_QUEUE_CAP];
static uint32_t ipc_channel_used = 0;
static uint32_t ipc_qhead = 0;
static uint32_t ipc_qused = 0;
static uint64_t ipc_seq = 1;
static uint64_t ipc_sent = 0;
static uint64_t ipc_received = 0;

void ipc_init(void) {
    uint32_t i;
    for (i = 0; i < IPC_CHANNEL_CAP; i++) {
        ipc_channels[i].used = 0;
        ipc_channels[i].id = 0;
        ipc_channels[i].depth = 0;
        ipc_channels[i].queued = 0;
        ipc_channels[i].sent = 0;
        ipc_channels[i].received = 0;
    }
    for (i = 0; i < IPC_QUEUE_CAP; i++) {
        ipc_queue[i].used = 0;
        ipc_queue[i].sequence = 0;
        ipc_queue[i].channel = 0;
        ipc_queue[i].sender = 0;
        ipc_queue[i].receiver = 0;
        ipc_queue[i].tag = 0;
        ipc_queue[i].payload = 0;
    }
    ipc_channel_used = 0;
    ipc_qhead = 0;
    ipc_qused = 0;
    ipc_seq = 1;
    ipc_sent = 0;
    ipc_received = 0;
}

uint32_t ipc_channel_count(void) {
    return ipc_channel_used;
}

uint64_t ipc_sent_count(void) {
    return ipc_sent;
}

uint64_t ipc_received_count(void) {
    return ipc_received;
}

uint64_t ipc_queued_count(void) {
    return (uint64_t)ipc_qused;
}

static struct ipc_channel *ipc_find(uint32_t id) {
    uint32_t i;
    for (i = 0; i < IPC_CHANNEL_CAP; i++) {
        if (ipc_channels[i].used && ipc_channels[i].id == id) {
            return &ipc_channels[i];
        }
    }
    return 0;
}

int ipc_channel_open(uint32_t id, uint32_t depth) {
    uint32_t i;
    if (depth == 0U || depth > IPC_QUEUE_CAP) {
        return IPC_STATUS_BADCH;
    }
    if (ipc_find(id)) {
        return IPC_STATUS_OK;
    }
    for (i = 0; i < IPC_CHANNEL_CAP; i++) {
        if (!ipc_channels[i].used) {
            ipc_channels[i].used = 1;
            ipc_channels[i].id = id;
            ipc_channels[i].depth = depth;
            ipc_channels[i].queued = 0;
            ipc_channels[i].sent = 0;
            ipc_channels[i].received = 0;
            ipc_channel_used = ipc_channel_used + 1U;
            return IPC_STATUS_OK;
        }
    }
    return IPC_STATUS_FULL;
}

int ipc_send(uint32_t channel, uint32_t sender, uint32_t receiver, uint32_t tag, uint64_t payload) {
    struct ipc_channel *ch = ipc_find(channel);
    uint32_t index;
    if (!ch) {
        return IPC_STATUS_BADCH;
    }
    if (ch->queued >= ch->depth || ipc_qused >= IPC_QUEUE_CAP) {
        return IPC_STATUS_FULL;
    }
    index = (ipc_qhead + ipc_qused) % IPC_QUEUE_CAP;
    ipc_queue[index].used = 1;
    ipc_queue[index].sequence = ipc_seq;
    ipc_queue[index].channel = channel;
    ipc_queue[index].sender = sender;
    ipc_queue[index].receiver = receiver;
    ipc_queue[index].tag = tag;
    ipc_queue[index].payload = payload;
    ipc_seq = ipc_seq + 1ULL;
    ipc_qused = ipc_qused + 1U;
    ch->queued = ch->queued + 1U;
    ch->sent = ch->sent + 1ULL;
    ipc_sent = ipc_sent + 1ULL;
    return IPC_STATUS_OK;
}

int ipc_recv(uint32_t channel, uint32_t receiver, struct ipc_message *out) {
    struct ipc_channel *ch = ipc_find(channel);
    uint32_t i;
    if (!out) {
        return IPC_STATUS_BADCH;
    }
    if (!ch) {
        return IPC_STATUS_BADCH;
    }
    for (i = 0; i < ipc_qused; i++) {
        uint32_t index = (ipc_qhead + i) % IPC_QUEUE_CAP;
        if (ipc_queue[index].used &&
            ipc_queue[index].channel == channel &&
            ipc_queue[index].receiver == receiver) {
            if (out) {
                *out = ipc_queue[index];
            }
            ipc_queue[index].used = 0;
            if (i == 0U) {
                ipc_qhead = (ipc_qhead + 1U) % IPC_QUEUE_CAP;
            }
            if (ipc_qused > 0U) {
                ipc_qused = ipc_qused - 1U;
            }
            if (ch->queued > 0U) {
                ch->queued = ch->queued - 1U;
            }
            ch->received = ch->received + 1ULL;
            ipc_received = ipc_received + 1ULL;
            return IPC_STATUS_OK;
        }
    }
    return IPC_STATUS_EMPTY;
}

int ipc_drop_sender(uint32_t sender) {
    uint32_t i;
    uint32_t dropped = 0;
    for (i = 0; i < IPC_QUEUE_CAP; i++) {
        if (ipc_queue[i].used && ipc_queue[i].sender == sender) {
            struct ipc_channel *ch = ipc_find(ipc_queue[i].channel);
            ipc_queue[i].used = 0;
            if (ipc_qused > 0U) {
                ipc_qused = ipc_qused - 1U;
            }
            if (ch && ch->queued > 0U) {
                ch->queued = ch->queued - 1U;
            }
            dropped = dropped + 1U;
        }
    }
    return dropped > 0U ? 0 : -1;
}

const struct ipc_channel *ipc_channel_get(uint32_t index) {
    if (index >= IPC_CHANNEL_CAP) {
        return 0;
    }
    return &ipc_channels[index];
}

int ipc_self_test(void) {
    struct ipc_message msg;
    ipc_init();
    if (ipc_channel_open(1U, 4U) != IPC_STATUS_OK) {
        return -1;
    }
    if (ipc_send(1U, 10U, 20U, 7U, 0x1234ULL) != IPC_STATUS_OK) {
        return -1;
    }
    if (ipc_recv(1U, 20U, &msg) != IPC_STATUS_OK || msg.tag != 7U) {
        return -1;
    }
    if (ipc_sent_count() == 0ULL || ipc_received_count() == 0ULL) {
        return -1;
    }
    return 0;
}
