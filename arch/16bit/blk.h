#ifndef ARCH_16BIT_BLK_H
#define ARCH_16BIT_BLK_H

#include <stdint.h>
#include "width.h"

#define BLK16_SECTOR_BYTES 512U
#define BLK16_SECTOR_COUNT 4U
#define BLK16_CHS_CYLINDERS 2U
#define BLK16_CHS_HEADS 2U
#define BLK16_CHS_SECTORS 2U

#define BLK16_STATUS_OK 0U
#define BLK16_STATUS_BADLBA 1U
#define BLK16_STATUS_BADOFF 2U
#define BLK16_STATUS_DENIED 3U
#define BLK16_STATUS_DIRTY 4U

void blk16_init(void);
uint16_t blk16_sector_count(void);
uint16_t blk16_sector_bytes(void);
uint16_t blk16_status(void);
uint16_t blk16_dirty_mask(void);
uint16_t blk16_read_count(void);
uint16_t blk16_write_count(void);
uint16_t blk16_flush_count(void);
uint16_t blk16_lba_from_chs(uint16_t cylinder, uint16_t head, uint16_t sector);
int blk16_chs_from_lba(uint16_t lba, uint16_t *cylinder, uint16_t *head, uint16_t *sector);
int blk16_offset_ok(uint16_t offset);
int blk16_read(uint16_t lba, uint16_t offset, uint8_t *out);
int blk16_write(uint16_t lba, uint16_t offset, uint8_t value);
int blk16_read_sector(uint16_t lba, uint8_t *buf);
int blk16_write_sector(uint16_t lba, const uint8_t *buf);
int blk16_flush(void);
const uint8_t *blk16_window(uint16_t lba);
int blk16_self_test(void);

#endif
