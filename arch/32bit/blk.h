#ifndef ARCH_32BIT_BLK_H
#define ARCH_32BIT_BLK_H

#include <stdint.h>
#include "width.h"

#define BLK32_SECTOR_BYTES 512U
#define BLK32_SECTOR_COUNT 16U
#define BLK32_QUEUE_CAP 8U
#define FS32_ENTRY_CAP 8U
#define FS32_NAME_LEN 16U
#define FS32_DATA_BYTES 64U

#define BLK32_OP_READ 1U
#define BLK32_OP_WRITE 2U
#define BLK32_OP_SYNC 3U

#define BLK32_REQ_IDLE 0U
#define BLK32_REQ_PENDING 1U
#define BLK32_REQ_DONE 2U
#define BLK32_REQ_ERROR 3U

#define BLK32_STATUS_OK 0U
#define BLK32_STATUS_FULL 1U
#define BLK32_STATUS_DENIED 2U
#define BLK32_STATUS_BADLBA 3U
#define BLK32_STATUS_NOTFOUND 4U

struct blk32_request {
    uint8_t op;
    uint8_t state;
    uint32_t lba;
    uint32_t count;
    uint32_t status;
};

struct fs32_entry {
    char name[FS32_NAME_LEN];
    uint8_t used;
    uint8_t type;
    uint32_t size;
    uint32_t start_lba;
    uint8_t data[FS32_DATA_BYTES];
};

void blk32_init(void);
uint32_t blk32_sector_count(void);
uint32_t blk32_sector_bytes(void);
uint32_t blk32_queue_depth(void);
uint32_t blk32_dirty_mask(void);
uint32_t blk32_status(void);
uint32_t blk32_read_count(void);
uint32_t blk32_write_count(void);
uint32_t blk32_flush_count(void);
int blk32_submit(uint8_t op, uint32_t lba, uint32_t count);
int blk32_process(void);
int blk32_flush(void);
const struct blk32_request *blk32_request(uint32_t index);

void fs32_init(void);
uint32_t fs32_entry_count(void);
int fs32_create(const char *name, uint8_t type);
int fs32_write(const char *name, const uint8_t *data, uint32_t len);
int fs32_read(const char *name, uint8_t *out, uint32_t max_len, uint32_t *out_len);
int fs32_stat(const char *name, struct fs32_entry *out);
int fs32_remove(const char *name);
int fs32_list(uint32_t index, struct fs32_entry *out);
int blk32_self_test(void);

#endif
