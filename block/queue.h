#ifndef BLOCK_QUEUE_H
#define BLOCK_QUEUE_H

#include <stddef.h>
#include <stdint.h>

#define BLOCK_QUEUE_CAP 32U
#define BLOCK_QUEUE_OP_READ 1U
#define BLOCK_QUEUE_OP_WRITE 2U
#define BLOCK_QUEUE_OP_FLUSH 3U
#define BLOCK_QUEUE_OP_SYNC 4U

#define BLOCK_QUEUE_STATE_IDLE 0U
#define BLOCK_QUEUE_STATE_PENDING 1U
#define BLOCK_QUEUE_STATE_DONE 2U
#define BLOCK_QUEUE_STATE_ERROR 3U

struct block_queue_request {
    uint32_t op;
    uint32_t state;
    uint64_t lba;
    uint32_t count;
    int status;
};

void block_queue_init(void);
uint32_t block_queue_depth(void);
uint64_t block_queue_dirty_count(void);
uint64_t block_queue_read_count(void);
uint64_t block_queue_write_count(void);
uint64_t block_queue_flush_count(void);
uint64_t block_queue_error_count(void);
int block_queue_submit(uint32_t op, uint64_t lba, uint32_t count);
int block_queue_process(void);
int block_queue_flush(void);
const struct block_queue_request *block_queue_get(uint32_t index);
int block_queue_self_test(void);

#endif
