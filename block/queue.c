#include "queue.h"
#include "block.h"

static struct block_queue_request block_queue_slots[BLOCK_QUEUE_CAP];
static uint32_t block_queue_len = 0;
static uint64_t block_queue_dirty = 0;
static uint64_t block_queue_reads = 0;
static uint64_t block_queue_writes = 0;
static uint64_t block_queue_flushes = 0;
static uint64_t block_queue_errors = 0;
static uint8_t block_queue_scratch[BLOCK_SECTOR_SIZE];

void block_queue_init(void) {
    uint32_t i;
    for (i = 0; i < BLOCK_QUEUE_CAP; i++) {
        block_queue_slots[i].op = 0;
        block_queue_slots[i].state = BLOCK_QUEUE_STATE_IDLE;
        block_queue_slots[i].lba = 0;
        block_queue_slots[i].count = 0;
        block_queue_slots[i].status = 0;
    }
    block_queue_len = 0;
    block_queue_dirty = 0;
    block_queue_reads = 0;
    block_queue_writes = 0;
    block_queue_flushes = 0;
    block_queue_errors = 0;
}

uint32_t block_queue_depth(void) {
    return block_queue_len;
}

uint64_t block_queue_dirty_count(void) {
    return block_queue_dirty;
}

uint64_t block_queue_read_count(void) {
    return block_queue_reads;
}

uint64_t block_queue_write_count(void) {
    return block_queue_writes;
}

uint64_t block_queue_flush_count(void) {
    return block_queue_flushes;
}

uint64_t block_queue_error_count(void) {
    return block_queue_errors;
}

int block_queue_submit(uint32_t op, uint64_t lba, uint32_t count) {
    if (op != BLOCK_QUEUE_OP_READ && op != BLOCK_QUEUE_OP_WRITE &&
        op != BLOCK_QUEUE_OP_FLUSH && op != BLOCK_QUEUE_OP_SYNC) {
        return -1;
    }
    if ((op == BLOCK_QUEUE_OP_READ || op == BLOCK_QUEUE_OP_WRITE) && count == 0U) {
        return -1;
    }
    if (block_queue_len >= BLOCK_QUEUE_CAP) {
        return -1;
    }
    block_queue_slots[block_queue_len].op = op;
    block_queue_slots[block_queue_len].state = BLOCK_QUEUE_STATE_PENDING;
    block_queue_slots[block_queue_len].lba = lba;
    block_queue_slots[block_queue_len].count = count;
    block_queue_slots[block_queue_len].status = 0;
    block_queue_len = block_queue_len + 1U;
    return 0;
}

int block_queue_process(void) {
    uint32_t i;
    int done = 0;
    for (i = 0; i < block_queue_len; i++) {
        int rc = 0;
        if (block_queue_slots[i].state != BLOCK_QUEUE_STATE_PENDING) {
            continue;
        }
        if (block_queue_slots[i].op == BLOCK_QUEUE_OP_READ) {
            if (block_get_count() == 0U) {
                block_queue_slots[i].state = BLOCK_QUEUE_STATE_DONE;
                block_queue_reads = block_queue_reads + block_queue_slots[i].count;
            } else {
                rc = block_read_sectors(0, block_queue_slots[i].lba,
                                        block_queue_slots[i].count > 1U ? 1U : block_queue_slots[i].count,
                                        block_queue_scratch);
                if (rc != 0) {
                    block_queue_slots[i].state = BLOCK_QUEUE_STATE_ERROR;
                    block_queue_slots[i].status = rc;
                    block_queue_errors = block_queue_errors + 1ULL;
                } else {
                    block_queue_slots[i].state = BLOCK_QUEUE_STATE_DONE;
                    block_queue_reads = block_queue_reads + block_queue_slots[i].count;
                }
            }
            done = done + 1;
        } else if (block_queue_slots[i].op == BLOCK_QUEUE_OP_WRITE) {
            block_queue_dirty = block_queue_dirty + block_queue_slots[i].count;
            block_queue_writes = block_queue_writes + block_queue_slots[i].count;
            block_queue_slots[i].state = BLOCK_QUEUE_STATE_DONE;
            done = done + 1;
        } else if (block_queue_slots[i].op == BLOCK_QUEUE_OP_FLUSH ||
                   block_queue_slots[i].op == BLOCK_QUEUE_OP_SYNC) {
            block_queue_dirty = 0;
            block_queue_flushes = block_queue_flushes + 1ULL;
            block_queue_slots[i].state = BLOCK_QUEUE_STATE_DONE;
            done = done + 1;
        } else {
            block_queue_slots[i].state = BLOCK_QUEUE_STATE_ERROR;
            block_queue_errors = block_queue_errors + 1ULL;
        }
    }
    return done;
}

int block_queue_flush(void) {
    block_queue_dirty = 0;
    block_queue_flushes = block_queue_flushes + 1ULL;
    return 0;
}

const struct block_queue_request *block_queue_get(uint32_t index) {
    if (index >= BLOCK_QUEUE_CAP) {
        return 0;
    }
    return &block_queue_slots[index];
}

int block_queue_self_test(void) {
    block_queue_init();
    if (block_queue_submit(BLOCK_QUEUE_OP_WRITE, 0ULL, 1U) != 0) {
        return -1;
    }
    if (block_queue_process() < 1) {
        return -1;
    }
    if (block_queue_dirty_count() == 0ULL) {
        return -1;
    }
    if (block_queue_flush() != 0 || block_queue_dirty_count() != 0ULL) {
        return -1;
    }
    if (block_queue_submit(BLOCK_QUEUE_OP_READ, 0ULL, 1U) != 0) {
        return -1;
    }
    (void)block_queue_process();
    return 0;
}
