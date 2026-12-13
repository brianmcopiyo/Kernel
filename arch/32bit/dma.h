#ifndef ARCH_32BIT_DMA_H
#define ARCH_32BIT_DMA_H

#include <stdint.h>
#include "width.h"

#define DMA32_RING_CAP 8U
#define AUDIT32_RING_CAP 16U

#define DMA32_DIR_TO_DEV 1U
#define DMA32_DIR_FROM_DEV 2U

#define DMA32_STATE_IDLE 0U
#define DMA32_STATE_PENDING 1U
#define DMA32_STATE_DONE 2U
#define DMA32_STATE_ERROR 3U

#define DMA32_STATUS_OK 0U
#define DMA32_STATUS_DENIED 1U
#define DMA32_STATUS_FULL 2U
#define DMA32_STATUS_BADADDR 3U

#define AUDIT32_EVENT_NONE 0U
#define AUDIT32_EVENT_DMA 1U
#define AUDIT32_EVENT_DENY 2U
#define AUDIT32_EVENT_POLICY 3U
#define AUDIT32_EVENT_WATCHDOG 4U
#define AUDIT32_EVENT_POWER 5U

#define PWR32_S0 0U
#define PWR32_S1 1U
#define PWR32_S3 3U

struct dma32_desc {
    uint32_t address;
    uint32_t length;
    uint8_t direction;
    uint8_t state;
    uint32_t status;
};

struct audit32_event {
    uint8_t used;
    uint8_t kind;
    uint32_t code;
    uint32_t tick;
};

void dma32_init(void);
uint32_t dma32_ring_depth(void);
uint32_t dma32_pending(void);
uint32_t dma32_completed(void);
uint32_t dma32_status(void);
uint32_t pwr32_state(void);
uint32_t pwr32_watchdog(void);
int dma32_range_ok(uint32_t address, uint32_t length);
int dma32_submit(uint32_t address, uint32_t length, uint8_t direction);
int dma32_process(void);
int pwr32_set_state(uint32_t state);
int pwr32_kick_watchdog(void);
uint32_t audit32_count(void);
uint32_t audit32_dropped(void);
int audit32_record(uint8_t kind, uint32_t code);
const struct audit32_event *audit32_get(uint32_t index);
int dma32_self_test(void);

#endif
