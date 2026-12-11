#include "block.h"

static struct block_device registered_devices[BLOCK_MAX_DEVICES];
static size_t registered_count = 0;

static void copy_name(char *dst, const char *src) {
    size_t i = 0;
    if (src != 0) {
        while (i + 1U < BLOCK_NAME_LEN && src[i] != '\0') {
            dst[i] = src[i];
            i++;
        }
    }
    dst[i] = '\0';
}

int block_register(const struct block_device *dev) {
    if (dev == 0 || registered_count >= BLOCK_MAX_DEVICES) {
        return -1;
    }

    struct block_device *slot = &registered_devices[registered_count++];
    copy_name(slot->name, dev->name);
    slot->sector_count = dev->sector_count;
    slot->sector_size = (dev->sector_size != 0) ? dev->sector_size : BLOCK_SECTOR_SIZE;
    slot->read = dev->read;
    slot->write = dev->write;
    slot->ctx = dev->ctx;
    return 0;
}

size_t block_get_count(void) {
    return registered_count;
}

const struct block_device *block_get_device(size_t index) {
    if (index >= registered_count) {
        return 0;
    }
    return &registered_devices[index];
}

int block_read_sectors(size_t index, uint64_t lba, uint32_t count, void *buf) {
    if (index >= registered_count || buf == 0 || count == 0) {
        return -1;
    }
    const struct block_device *dev = &registered_devices[index];
    if (dev->read == 0) {
        return -1;
    }
    return dev->read(dev->ctx, lba, count, buf);
}

int block_write_sectors(size_t index, uint64_t lba, uint32_t count, const void *buf) {
    if (index >= registered_count || buf == 0 || count == 0) {
        return -1;
    }
    const struct block_device *dev = &registered_devices[index];
    if (dev->write == 0) {
        return -1;
    }
    return dev->write(dev->ctx, lba, count, buf);
}
