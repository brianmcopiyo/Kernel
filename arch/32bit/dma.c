#include "dma.h"
#include "priv.h"

static struct dma32_desc dma32_ring[DMA32_RING_CAP];
static struct audit32_event audit32_ring[AUDIT32_RING_CAP];
static uint32_t dma32_head = 0;
static uint32_t dma32_len = 0;
static uint32_t dma32_done = 0;
static uint32_t dma32_last_status = DMA32_STATUS_OK;
static uint32_t audit32_head = 0;
static uint32_t audit32_used = 0;
static uint32_t audit32_drop = 0;
static uint32_t audit32_ticks = 0;
static uint32_t pwr32_mode = PWR32_S0;
static uint32_t pwr32_wdog = 0;

static int dma32_priv_ok(void) {
    if (priv32_is_user()) {
        dma32_last_status = DMA32_STATUS_DENIED;
        (void)audit32_record(AUDIT32_EVENT_DENY, PRIV32_STATUS_DENIED);
        return 0;
    }
    return 1;
}

int audit32_record(uint8_t kind, uint32_t code) {
    uint32_t index;
    if (audit32_used >= AUDIT32_RING_CAP) {
        audit32_drop = audit32_drop + 1U;
        audit32_head = (audit32_head + 1U) % AUDIT32_RING_CAP;
        audit32_used = AUDIT32_RING_CAP - 1U;
    }
    index = (audit32_head + audit32_used) % AUDIT32_RING_CAP;
    audit32_ring[index].used = 1;
    audit32_ring[index].kind = kind;
    audit32_ring[index].code = code;
    audit32_ring[index].tick = audit32_ticks;
    audit32_used = audit32_used + 1U;
    audit32_ticks = audit32_ticks + 1U;
    return 0;
}

void dma32_init(void) {
    uint32_t i;
    for (i = 0; i < DMA32_RING_CAP; i++) {
        dma32_ring[i].address = 0;
        dma32_ring[i].length = 0;
        dma32_ring[i].direction = 0;
        dma32_ring[i].state = DMA32_STATE_IDLE;
        dma32_ring[i].status = DMA32_STATUS_OK;
    }
    for (i = 0; i < AUDIT32_RING_CAP; i++) {
        audit32_ring[i].used = 0;
        audit32_ring[i].kind = AUDIT32_EVENT_NONE;
        audit32_ring[i].code = 0;
        audit32_ring[i].tick = 0;
    }
    dma32_head = 0;
    dma32_len = 0;
    dma32_done = 0;
    dma32_last_status = DMA32_STATUS_OK;
    audit32_head = 0;
    audit32_used = 0;
    audit32_drop = 0;
    audit32_ticks = 0;
    pwr32_mode = PWR32_S0;
    pwr32_wdog = 0;
}

uint32_t dma32_ring_depth(void) {
    return DMA32_RING_CAP;
}

uint32_t dma32_pending(void) {
    return dma32_len;
}

uint32_t dma32_completed(void) {
    return dma32_done;
}

uint32_t dma32_status(void) {
    return dma32_last_status;
}

uint32_t pwr32_state(void) {
    return pwr32_mode;
}

uint32_t pwr32_watchdog(void) {
    return pwr32_wdog;
}

int dma32_range_ok(uint32_t address, uint32_t length) {
    if (length == 0U) {
        return 0;
    }
    if (!variant_span32_ok(address, length)) {
        return 0;
    }
    if ((address & 0xFFF00000U) == 0xFFF00000U) {
        return 0;
    }
    return 1;
}

int dma32_submit(uint32_t address, uint32_t length, uint8_t direction) {
    uint32_t index;
    if (!dma32_priv_ok()) {
        return -1;
    }
    if (length == 0U || (direction != DMA32_DIR_TO_DEV && direction != DMA32_DIR_FROM_DEV)) {
        dma32_last_status = DMA32_STATUS_BADADDR;
        return -1;
    }
    if (!dma32_range_ok(address, length)) {
        dma32_last_status = DMA32_STATUS_BADADDR;
        return -1;
    }
    if (dma32_len >= DMA32_RING_CAP) {
        dma32_last_status = DMA32_STATUS_FULL;
        return -1;
    }
    index = (dma32_head + dma32_len) % DMA32_RING_CAP;
    dma32_ring[index].address = address;
    dma32_ring[index].length = length;
    dma32_ring[index].direction = direction;
    dma32_ring[index].state = DMA32_STATE_PENDING;
    dma32_ring[index].status = DMA32_STATUS_OK;
    dma32_len = dma32_len + 1U;
    dma32_last_status = DMA32_STATUS_OK;
    (void)audit32_record(AUDIT32_EVENT_DMA, address);
    return 0;
}

int dma32_process(void) {
    uint32_t i;
    uint32_t processed = 0;
    if (!dma32_priv_ok()) {
        return -1;
    }
    for (i = 0; i < dma32_len; i++) {
        uint32_t index = (dma32_head + i) % DMA32_RING_CAP;
        if (dma32_ring[index].state != DMA32_STATE_PENDING) {
            continue;
        }
        dma32_ring[index].state = DMA32_STATE_DONE;
        dma32_done = dma32_done + 1U;
        processed = processed + 1U;
    }
    dma32_head = (dma32_head + dma32_len) % DMA32_RING_CAP;
    dma32_len = 0;
    dma32_last_status = DMA32_STATUS_OK;
    return (int)processed;
}

int pwr32_set_state(uint32_t state) {
    if (!dma32_priv_ok()) {
        return -1;
    }
    if (state != PWR32_S0 && state != PWR32_S1 && state != PWR32_S3) {
        dma32_last_status = DMA32_STATUS_BADADDR;
        return -1;
    }
    pwr32_mode = state;
    (void)audit32_record(AUDIT32_EVENT_POWER, state);
    dma32_last_status = DMA32_STATUS_OK;
    return 0;
}

int pwr32_kick_watchdog(void) {
    if (!dma32_priv_ok()) {
        return -1;
    }
    pwr32_wdog = pwr32_wdog + 1U;
    (void)audit32_record(AUDIT32_EVENT_WATCHDOG, pwr32_wdog);
    dma32_last_status = DMA32_STATUS_OK;
    return 0;
}

uint32_t audit32_count(void) {
    return audit32_used;
}

uint32_t audit32_dropped(void) {
    return audit32_drop;
}

const struct audit32_event *audit32_get(uint32_t index) {
    uint32_t real;
    if (index >= audit32_used) {
        return 0;
    }
    real = (audit32_head + index) % AUDIT32_RING_CAP;
    return &audit32_ring[real];
}

int dma32_self_test(void) {
    dma32_init();
    if (!dma32_range_ok(0xC0001000U, 64U) || dma32_range_ok(0xFFFFFFF0U, 32U)) {
        return -1;
    }
    if (dma32_submit(0xC0001000U, 64U, DMA32_DIR_TO_DEV) != 0) {
        return -1;
    }
    if (dma32_process() < 1 || dma32_completed() == 0U) {
        return -1;
    }
    if (pwr32_set_state(PWR32_S1) != 0 || pwr32_state() != PWR32_S1) {
        return -1;
    }
    if (pwr32_kick_watchdog() != 0 || pwr32_watchdog() == 0U) {
        return -1;
    }
    if (audit32_record(AUDIT32_EVENT_POLICY, 1U) != 0 || audit32_count() == 0U) {
        return -1;
    }
    return 0;
}
