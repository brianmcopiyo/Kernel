#include "dma.h"
#include "../arch/variant.h"

static struct dma_descriptor dma_ring[DMA_RING_CAP];
static uint32_t dma_len = 0;
static struct dma_power_stats dma_stats;

void dma_init(void) {
    uint32_t i;
    for (i = 0; i < DMA_RING_CAP; i++) {
        dma_ring[i].address = 0;
        dma_ring[i].length = 0;
        dma_ring[i].direction = 0;
        dma_ring[i].state = DMA_STATE_IDLE;
        dma_ring[i].status = 0;
    }
    dma_len = 0;
    dma_stats.transfers = 0;
    dma_stats.bytes = 0;
    dma_stats.errors = 0;
    dma_stats.pending = 0;
    dma_stats.power_state = PWR_STATE_S0;
    dma_stats.subsystem_mask = 0x0FU;
    dma_stats.watchdog_kicks = 0;
}

uint32_t dma_ring_depth(void) {
    return DMA_RING_CAP;
}

uint64_t dma_pending_count(void) {
    return dma_stats.pending;
}

uint64_t dma_transfer_count(void) {
    return dma_stats.transfers;
}

uint64_t dma_byte_count(void) {
    return dma_stats.bytes;
}

uint64_t dma_error_count(void) {
    return dma_stats.errors;
}

uint32_t dma_power_state(void) {
    return dma_stats.power_state;
}

uint32_t dma_subsystem_mask(void) {
    return dma_stats.subsystem_mask;
}

uint64_t dma_watchdog_kicks(void) {
    return dma_stats.watchdog_kicks;
}

int dma_range_ok(uint64_t address, uint32_t length) {
    uint64_t end;
    if (length == 0U) {
        return 0;
    }
    end = address + (uint64_t)length;
    if (end < address) {
        return 0;
    }
    if (address < 0xffffffff80000000ULL && address >= 0x0000800000000000ULL) {
        return 0;
    }
    if (!variant_canonical_addr_ok(address) || !variant_canonical_addr_ok(end - 1ULL)) {
        return 0;
    }
    if (variant_dma_bound_ok(address, (uint64_t)length) == 0 &&
        !variant_higher_half_ok(address)) {
        return 0;
    }
    return 1;
}

int dma_submit(uint64_t address, uint32_t length, uint32_t direction) {
    if (length == 0U || (direction != DMA_DIR_TO_DEVICE && direction != DMA_DIR_FROM_DEVICE)) {
        dma_stats.errors = dma_stats.errors + 1ULL;
        return -1;
    }
    if (!dma_range_ok(address, length)) {
        dma_stats.errors = dma_stats.errors + 1ULL;
        return -1;
    }
    if (dma_len >= DMA_RING_CAP) {
        dma_stats.errors = dma_stats.errors + 1ULL;
        return -1;
    }
    dma_ring[dma_len].address = address;
    dma_ring[dma_len].length = length;
    dma_ring[dma_len].direction = direction;
    dma_ring[dma_len].state = DMA_STATE_PENDING;
    dma_ring[dma_len].status = 0;
    dma_len = dma_len + 1U;
    dma_stats.pending = (uint64_t)dma_len;
    return 0;
}

int dma_process(void) {
    uint32_t i;
    uint32_t done = 0;
    for (i = 0; i < dma_len; i++) {
        if (dma_ring[i].state != DMA_STATE_PENDING) {
            continue;
        }
        dma_ring[i].state = DMA_STATE_COMPLETE;
        dma_stats.transfers = dma_stats.transfers + 1ULL;
        dma_stats.bytes = dma_stats.bytes + (uint64_t)dma_ring[i].length;
        done = done + 1U;
    }
    dma_len = 0;
    dma_stats.pending = 0;
    return (int)done;
}

int dma_set_power_state(uint32_t state) {
    if (state != PWR_STATE_S0 && state != PWR_STATE_S1 &&
        state != PWR_STATE_S3 && state != PWR_STATE_S5) {
        return -1;
    }
    dma_stats.power_state = state;
    return 0;
}

int dma_set_subsystem(uint32_t mask) {
    dma_stats.subsystem_mask = mask;
    return 0;
}

int dma_kick_watchdog(void) {
    dma_stats.watchdog_kicks = dma_stats.watchdog_kicks + 1ULL;
    return 0;
}

void dma_get_stats(struct dma_power_stats *out) {
    if (!out) {
        return;
    }
    *out = dma_stats;
}

const struct dma_descriptor *dma_get(uint32_t index) {
    if (index >= DMA_RING_CAP) {
        return 0;
    }
    return &dma_ring[index];
}

int dma_self_test(void) {
    struct dma_power_stats stats;
    dma_init();
    if (!dma_range_ok(0x1000ULL, 64U) || dma_range_ok(~0ULL - 8ULL, 32U)) {
        return -1;
    }
    if (dma_submit(0x1000ULL, 64U, DMA_DIR_TO_DEVICE) != 0) {
        return -1;
    }
    if (dma_process() < 1) {
        return -1;
    }
    if (dma_set_power_state(PWR_STATE_S1) != 0 || dma_power_state() != PWR_STATE_S1) {
        return -1;
    }
    if (dma_kick_watchdog() != 0) {
        return -1;
    }
    dma_get_stats(&stats);
    if (stats.transfers == 0ULL || stats.watchdog_kicks == 0ULL) {
        return -1;
    }
    return 0;
}
