#ifndef ARCH_8BIT_BLK_H
#define ARCH_8BIT_BLK_H

#include <stdint.h>
#include "width.h"

#define BLK8_SECTOR_COUNT 8U
#define BLK8_SECTOR_BYTES 16U
#define BLK8_TOTAL_BYTES (BLK8_SECTOR_COUNT * BLK8_SECTOR_BYTES)

#define BLK8_STATUS_OK 0U
#define BLK8_STATUS_BADIDX 1U
#define BLK8_STATUS_BADOFF 2U
#define BLK8_STATUS_DENIED 3U
#define BLK8_STATUS_DIRTY 4U

void blk8_init(void);
uint8_t blk8_sector_count(void);
uint8_t blk8_sector_bytes(void);
uint8_t blk8_status(void);
uint8_t blk8_dirty_mask(void);
uint8_t blk8_erase_count(void);
uint8_t blk8_read_count(void);
uint8_t blk8_write_count(void);
int blk8_read(uint8_t sector, uint8_t offset, uint8_t *out);
int blk8_write(uint8_t sector, uint8_t offset, uint8_t value);
int blk8_erase(uint8_t sector);
int blk8_flush(void);
const uint8_t *blk8_window(uint8_t sector);
int blk8_self_test(void);

#endif
