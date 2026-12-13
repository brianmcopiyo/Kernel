#include "blk.h"
#include "priv.h"
#include "irq.h"

static uint8_t blk8_data[BLK8_TOTAL_BYTES];
static uint8_t blk8_dirty = 0;
static uint8_t blk8_last_status = BLK8_STATUS_OK;
static uint8_t blk8_reads = 0;
static uint8_t blk8_writes = 0;
static uint8_t blk8_erases = 0;

static int blk8_access_ok(uint8_t sector, uint8_t offset) {
    if (sector >= BLK8_SECTOR_COUNT) {
        blk8_last_status = BLK8_STATUS_BADIDX;
        return 0;
    }
    if (offset >= BLK8_SECTOR_BYTES) {
        blk8_last_status = BLK8_STATUS_BADOFF;
        return 0;
    }
    if (priv8_is_user() && !priv8_bank_allowed(sector)) {
        blk8_last_status = BLK8_STATUS_DENIED;
        return 0;
    }
    return 1;
}

void blk8_init(void) {
    uint16_t i;
    for (i = 0; i < BLK8_TOTAL_BYTES; i++) {
        blk8_data[i] = 0xFFU;
    }
    blk8_dirty = 0;
    blk8_last_status = BLK8_STATUS_OK;
    blk8_reads = 0;
    blk8_writes = 0;
    blk8_erases = 0;
}

uint8_t blk8_sector_count(void) {
    return BLK8_SECTOR_COUNT;
}

uint8_t blk8_sector_bytes(void) {
    return BLK8_SECTOR_BYTES;
}

uint8_t blk8_status(void) {
    return blk8_last_status;
}

uint8_t blk8_dirty_mask(void) {
    return blk8_dirty;
}

uint8_t blk8_erase_count(void) {
    return blk8_erases;
}

uint8_t blk8_read_count(void) {
    return blk8_reads;
}

uint8_t blk8_write_count(void) {
    return blk8_writes;
}

int blk8_read(uint8_t sector, uint8_t offset, uint8_t *out) {
    uint16_t index;
    if (!out) {
        blk8_last_status = BLK8_STATUS_BADOFF;
        return -1;
    }
    if (!blk8_access_ok(sector, offset)) {
        return -1;
    }
    index = (uint16_t)((uint16_t)sector * BLK8_SECTOR_BYTES + offset);
    *out = blk8_data[index];
    blk8_reads = variant_add8_sat(blk8_reads, 1U);
    blk8_last_status = BLK8_STATUS_OK;
    return 0;
}

int blk8_write(uint8_t sector, uint8_t offset, uint8_t value) {
    uint16_t index;
    if (!blk8_access_ok(sector, offset)) {
        return -1;
    }
    index = (uint16_t)((uint16_t)sector * BLK8_SECTOR_BYTES + offset);
    blk8_data[index] = value;
    blk8_dirty = (uint8_t)(blk8_dirty | (uint8_t)(1U << (sector & 0x07U)));
    blk8_writes = variant_add8_sat(blk8_writes, 1U);
    irq8_set_bank_status(sector);
    blk8_last_status = BLK8_STATUS_DIRTY;
    return 0;
}

int blk8_erase(uint8_t sector) {
    uint8_t i;
    if (sector >= BLK8_SECTOR_COUNT) {
        blk8_last_status = BLK8_STATUS_BADIDX;
        return -1;
    }
    if (priv8_is_user() && !priv8_bank_allowed(sector)) {
        blk8_last_status = BLK8_STATUS_DENIED;
        return -1;
    }
    for (i = 0; i < BLK8_SECTOR_BYTES; i++) {
        blk8_data[(uint16_t)sector * BLK8_SECTOR_BYTES + i] = 0xFFU;
    }
    blk8_dirty = (uint8_t)(blk8_dirty | (uint8_t)(1U << (sector & 0x07U)));
    blk8_erases = variant_add8_sat(blk8_erases, 1U);
    blk8_last_status = BLK8_STATUS_DIRTY;
    return 0;
}

int blk8_flush(void) {
    blk8_dirty = 0;
    blk8_last_status = BLK8_STATUS_OK;
    return 0;
}

const uint8_t *blk8_window(uint8_t sector) {
    if (sector >= BLK8_SECTOR_COUNT) {
        return 0;
    }
    return &blk8_data[(uint16_t)sector * BLK8_SECTOR_BYTES];
}

int blk8_self_test(void) {
    uint8_t value = 0;
    blk8_init();
    if (blk8_write(0U, 1U, 0xA5U) != 0) {
        return -1;
    }
    if (blk8_read(0U, 1U, &value) != 0 || value != 0xA5U) {
        return -1;
    }
    if (blk8_dirty_mask() == 0U) {
        return -1;
    }
    if (blk8_erase(0U) != 0 || blk8_read(0U, 1U, &value) != 0 || value != 0xFFU) {
        return -1;
    }
    if (blk8_flush() != 0 || blk8_dirty_mask() != 0U) {
        return -1;
    }
    if (blk8_write(8U, 0U, 0x11U) == 0) {
        return -1;
    }
    return 0;
}
