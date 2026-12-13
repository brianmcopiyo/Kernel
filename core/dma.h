#ifndef CORE_DMA_H
#define CORE_DMA_H

#include <stdint.h>

#define DMA_RING_CAP 32U
#define DMA_DIR_TO_DEVICE 1U
#define DMA_DIR_FROM_DEVICE 2U

#define DMA_STATE_IDLE 0U
#define DMA_STATE_PENDING 1U
#define DMA_STATE_COMPLETE 2U
#define DMA_STATE_ERROR 3U

#define PWR_STATE_S0 0U
#define PWR_STATE_S1 1U
#define PWR_STATE_S3 3U
#define PWR_STATE_S5 5U

struct dma_descriptor {
    uint64_t address;
    uint32_t length;
    uint32_t direction;
    uint32_t state;
    int status;
};

struct dma_power_stats {
    uint64_t transfers;
    uint64_t bytes;
    uint64_t errors;
    uint64_t pending;
    uint32_t power_state;
    uint32_t subsystem_mask;
    uint64_t watchdog_kicks;
};

void dma_init(void);
uint32_t dma_ring_depth(void);
uint64_t dma_pending_count(void);
uint64_t dma_transfer_count(void);
uint64_t dma_byte_count(void);
uint64_t dma_error_count(void);
uint32_t dma_power_state(void);
uint32_t dma_subsystem_mask(void);
uint64_t dma_watchdog_kicks(void);
int dma_range_ok(uint64_t address, uint32_t length);
int dma_submit(uint64_t address, uint32_t length, uint32_t direction);
int dma_process(void);
int dma_set_power_state(uint32_t state);
int dma_set_subsystem(uint32_t mask);
int dma_kick_watchdog(void);
void dma_get_stats(struct dma_power_stats *out);
const struct dma_descriptor *dma_get(uint32_t index);
int dma_self_test(void);

#endif
