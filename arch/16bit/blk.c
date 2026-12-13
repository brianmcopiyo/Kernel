#include "blk.h"
#include "priv.h"
#include "interrupt.h"

static uint8_t blk16_data[BLK16_SECTOR_COUNT][BLK16_SECTOR_BYTES];
static uint16_t blk16_dirty = 0;
static uint16_t blk16_last_status = BLK16_STATUS_OK;
static uint16_t blk16_reads = 0;
static uint16_t blk16_writes = 0;
static uint16_t blk16_flushes = 0;

static int blk16_access_ok(uint16_t lba, uint16_t offset) {
    if (lba >= BLK16_SECTOR_COUNT) {
        blk16_last_status = BLK16_STATUS_BADLBA;
        return 0;
    }
    if (!blk16_offset_ok(offset)) {
        blk16_last_status = BLK16_STATUS_BADOFF;
        return 0;
    }
    if (priv16_is_user() && !priv16_segment_allowed(0x1000U, offset)) {
        blk16_last_status = BLK16_STATUS_DENIED;
        return 0;
    }
    if (!interrupt16_linear_ok((uint32_t)lba * BLK16_SECTOR_BYTES + offset)) {
        blk16_last_status = BLK16_STATUS_BADOFF;
        return 0;
    }
    return 1;
}

void blk16_init(void) {
    uint16_t s;
    uint16_t i;
    for (s = 0; s < BLK16_SECTOR_COUNT; s++) {
        for (i = 0; i < BLK16_SECTOR_BYTES; i++) {
            blk16_data[s][i] = 0;
        }
    }
    blk16_dirty = 0;
    blk16_last_status = BLK16_STATUS_OK;
    blk16_reads = 0;
    blk16_writes = 0;
    blk16_flushes = 0;
}

uint16_t blk16_sector_count(void) {
    return BLK16_SECTOR_COUNT;
}

uint16_t blk16_sector_bytes(void) {
    return BLK16_SECTOR_BYTES;
}

uint16_t blk16_status(void) {
    return blk16_last_status;
}

uint16_t blk16_dirty_mask(void) {
    return blk16_dirty;
}

uint16_t blk16_read_count(void) {
    return blk16_reads;
}

uint16_t blk16_write_count(void) {
    return blk16_writes;
}

uint16_t blk16_flush_count(void) {
    return blk16_flushes;
}

uint16_t blk16_lba_from_chs(uint16_t cylinder, uint16_t head, uint16_t sector) {
    uint32_t lba;
    if (cylinder >= BLK16_CHS_CYLINDERS || head >= BLK16_CHS_HEADS ||
        sector == 0U || sector > BLK16_CHS_SECTORS) {
        return 0xFFFFU;
    }
    lba = ((uint32_t)cylinder * BLK16_CHS_HEADS + (uint32_t)head) * BLK16_CHS_SECTORS +
          ((uint32_t)sector - 1U);
    if (lba >= BLK16_SECTOR_COUNT || lba > 0xFFFFU) {
        return 0xFFFFU;
    }
    return (uint16_t)lba;
}

int blk16_chs_from_lba(uint16_t lba, uint16_t *cylinder, uint16_t *head, uint16_t *sector) {
    uint16_t temp;
    if (lba >= BLK16_SECTOR_COUNT || !cylinder || !head || !sector) {
        return -1;
    }
    temp = lba;
    *sector = (uint16_t)((temp % BLK16_CHS_SECTORS) + 1U);
    temp = (uint16_t)(temp / BLK16_CHS_SECTORS);
    *head = (uint16_t)(temp % BLK16_CHS_HEADS);
    *cylinder = (uint16_t)(temp / BLK16_CHS_HEADS);
    return 0;
}

int blk16_offset_ok(uint16_t offset) {
    return (offset < BLK16_SECTOR_BYTES) ? 1 : 0;
}

int blk16_read(uint16_t lba, uint16_t offset, uint8_t *out) {
    if (!out) {
        blk16_last_status = BLK16_STATUS_BADOFF;
        return -1;
    }
    if (!blk16_access_ok(lba, offset)) {
        return -1;
    }
    *out = blk16_data[lba][offset];
    blk16_reads = (uint16_t)(blk16_reads + 1U);
    blk16_last_status = BLK16_STATUS_OK;
    return 0;
}

int blk16_write(uint16_t lba, uint16_t offset, uint8_t value) {
    if (!blk16_access_ok(lba, offset)) {
        return -1;
    }
    blk16_data[lba][offset] = value;
    blk16_dirty = (uint16_t)(blk16_dirty | (uint16_t)(1U << lba));
    blk16_writes = (uint16_t)(blk16_writes + 1U);
    blk16_last_status = BLK16_STATUS_DIRTY;
    return 0;
}

int blk16_read_sector(uint16_t lba, uint8_t *buf) {
    uint16_t i;
    if (!buf || lba >= BLK16_SECTOR_COUNT) {
        blk16_last_status = BLK16_STATUS_BADLBA;
        return -1;
    }
    for (i = 0; i < BLK16_SECTOR_BYTES; i++) {
        buf[i] = blk16_data[lba][i];
    }
    blk16_reads = (uint16_t)(blk16_reads + 1U);
    blk16_last_status = BLK16_STATUS_OK;
    return 0;
}

int blk16_write_sector(uint16_t lba, const uint8_t *buf) {
    uint16_t i;
    uint32_t last;
    if (!buf || lba >= BLK16_SECTOR_COUNT) {
        blk16_last_status = BLK16_STATUS_BADLBA;
        return -1;
    }
    last = (uint32_t)lba * BLK16_SECTOR_BYTES + (BLK16_SECTOR_BYTES - 1U);
    if (!interrupt16_linear_ok((uint32_t)lba * BLK16_SECTOR_BYTES) || !interrupt16_linear_ok(last)) {
        blk16_last_status = BLK16_STATUS_BADOFF;
        return -1;
    }
    if (priv16_is_user() && !priv16_segment_allowed(0x1000U, 0U)) {
        blk16_last_status = BLK16_STATUS_DENIED;
        return -1;
    }
    for (i = 0; i < BLK16_SECTOR_BYTES; i++) {
        blk16_data[lba][i] = buf[i];
    }
    blk16_dirty = (uint16_t)(blk16_dirty | (uint16_t)(1U << lba));
    blk16_writes = (uint16_t)(blk16_writes + 1U);
    blk16_last_status = BLK16_STATUS_DIRTY;
    return 0;
}

int blk16_flush(void) {
    blk16_dirty = 0;
    blk16_flushes = (uint16_t)(blk16_flushes + 1U);
    blk16_last_status = BLK16_STATUS_OK;
    return 0;
}

const uint8_t *blk16_window(uint16_t lba) {
    if (lba >= BLK16_SECTOR_COUNT) {
        return 0;
    }
    return blk16_data[lba];
}

int blk16_self_test(void) {
    uint8_t value = 0;
    uint16_t cyl = 0;
    uint16_t head = 0;
    uint16_t sector = 0;
    uint16_t lba;
    blk16_init();
    lba = blk16_lba_from_chs(0U, 0U, 1U);
    if (lba != 0U || blk16_chs_from_lba(0U, &cyl, &head, &sector) != 0) {
        return -1;
    }
    if (blk16_write(0U, 0U, 0x5AU) != 0 || blk16_read(0U, 0U, &value) != 0 || value != 0x5AU) {
        return -1;
    }
    if (blk16_offset_ok(512U) || !blk16_offset_ok(511U)) {
        return -1;
    }
    if (blk16_flush() != 0 || blk16_dirty_mask() != 0U) {
        return -1;
    }
    if (blk16_write(4U, 0U, 1U) == 0) {
        return -1;
    }
    return 0;
}
