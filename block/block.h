#ifndef BLOCK_BLOCK_H
#define BLOCK_BLOCK_H

#include <stddef.h>
#include <stdint.h>

#define BLOCK_MAX_DEVICES 16U
#define BLOCK_SECTOR_SIZE 512ULL
#define BLOCK_NAME_LEN    16U

struct block_device {
    char name[BLOCK_NAME_LEN];
    uint64_t sector_count;
    uint64_t sector_size;
    int (*read)(void *ctx, uint64_t lba, uint32_t count, void *buf);
    int (*write)(void *ctx, uint64_t lba, uint32_t count, const void *buf);
    void *ctx;
};

int block_register(const struct block_device *dev);
size_t block_get_count(void);
const struct block_device *block_get_device(size_t index);
int block_read_sectors(size_t index, uint64_t lba, uint32_t count, void *buf);
int block_write_sectors(size_t index, uint64_t lba, uint32_t count, const void *buf);

#endif
