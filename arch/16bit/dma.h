#ifndef ARCH_16BIT_DMA_H
#define ARCH_16BIT_DMA_H

#include <stdint.h>
#include "width.h"

#define DMA16_ADDR_LIMIT 0xFFFFFU
#define DMA16_CHANNEL_CAP 4U

#define DMA16_DIR_READ 1U
#define DMA16_DIR_WRITE 2U

#define DMA16_STATUS_OK 0U
#define DMA16_STATUS_DENIED 1U
#define DMA16_STATUS_RANGE 2U
#define DMA16_STATUS_BADLEN 3U
#define DMA16_STATUS_BUSY 4U

#define AUDIT16_EVENT_NONE 0U
#define AUDIT16_EVENT_DMA 1U
#define AUDIT16_EVENT_CHECK 2U
#define AUDIT16_EVENT_DENY 3U

struct dma16_channel {
    uint16_t segment;
    uint16_t offset;
    uint16_t count;
    uint16_t direction;
    uint16_t status;
    uint8_t active;
};

void dma16_init(void);
uint16_t dma16_channel_count(void);
uint16_t dma16_status(void);
uint16_t dma16_transfer_count(void);
int dma16_range_ok(uint16_t segment, uint16_t offset, uint16_t count);
int dma16_setup(uint8_t channel, uint16_t segment, uint16_t offset, uint16_t count, uint16_t direction);
int dma16_start(uint8_t channel);
const struct dma16_channel *dma16_get(uint8_t channel);
uint16_t audit16_checksum(const uint8_t *data, uint16_t len);
uint16_t audit16_event_count(void);
uint16_t audit16_last_event(void);
int audit16_record(uint16_t event);
int dma16_self_test(void);

#endif
