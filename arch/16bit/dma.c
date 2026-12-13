#include "dma.h"
#include "priv.h"
#include "interrupt.h"

static struct dma16_channel dma16_channels[DMA16_CHANNEL_CAP];
static uint16_t dma16_transfers = 0;
static uint16_t dma16_last_status = DMA16_STATUS_OK;
static uint16_t audit16_events = 0;
static uint16_t audit16_last = AUDIT16_EVENT_NONE;

int audit16_record(uint16_t event) {
    audit16_last = event;
    if (audit16_events < 0xFFFFU) {
        audit16_events = (uint16_t)(audit16_events + 1U);
    }
    return 0;
}

void dma16_init(void) {
    uint8_t i;
    for (i = 0; i < DMA16_CHANNEL_CAP; i++) {
        dma16_channels[i].segment = 0;
        dma16_channels[i].offset = 0;
        dma16_channels[i].count = 0;
        dma16_channels[i].direction = 0;
        dma16_channels[i].status = DMA16_STATUS_OK;
        dma16_channels[i].active = 0;
    }
    dma16_transfers = 0;
    dma16_last_status = DMA16_STATUS_OK;
    audit16_events = 0;
    audit16_last = AUDIT16_EVENT_NONE;
}

uint16_t dma16_channel_count(void) {
    return DMA16_CHANNEL_CAP;
}

uint16_t dma16_status(void) {
    return dma16_last_status;
}

uint16_t dma16_transfer_count(void) {
    return dma16_transfers;
}

int dma16_range_ok(uint16_t segment, uint16_t offset, uint16_t count) {
    uint32_t linear;
    uint32_t end;
    if (count == 0U) {
        return 0;
    }
    if (!variant_segment_fits(segment, offset)) {
        return 0;
    }
    linear = ((uint32_t)segment << 4) + (uint32_t)offset;
    end = linear + (uint32_t)count;
    if (linear > DMA16_ADDR_LIMIT || end < linear || end - 1U > DMA16_ADDR_LIMIT) {
        return 0;
    }
    if (!interrupt16_linear_ok(linear) || !interrupt16_linear_ok(end - 1U)) {
        return 0;
    }
    return 1;
}

int dma16_setup(uint8_t channel, uint16_t segment, uint16_t offset, uint16_t count, uint16_t direction) {
    if (priv16_is_user()) {
        dma16_last_status = DMA16_STATUS_DENIED;
        (void)audit16_record(AUDIT16_EVENT_DENY);
        return -1;
    }
    if (channel >= DMA16_CHANNEL_CAP) {
        dma16_last_status = DMA16_STATUS_BADLEN;
        return -1;
    }
    if (direction != DMA16_DIR_READ && direction != DMA16_DIR_WRITE) {
        dma16_last_status = DMA16_STATUS_BADLEN;
        return -1;
    }
    if (!dma16_range_ok(segment, offset, count)) {
        dma16_last_status = DMA16_STATUS_RANGE;
        return -1;
    }
    if (!priv16_segment_allowed(segment, offset)) {
        dma16_last_status = DMA16_STATUS_DENIED;
        return -1;
    }
    dma16_channels[channel].segment = segment;
    dma16_channels[channel].offset = offset;
    dma16_channels[channel].count = count;
    dma16_channels[channel].direction = direction;
    dma16_channels[channel].status = DMA16_STATUS_OK;
    dma16_channels[channel].active = 0;
    dma16_last_status = DMA16_STATUS_OK;
    return 0;
}

int dma16_start(uint8_t channel) {
    if (priv16_is_user()) {
        dma16_last_status = DMA16_STATUS_DENIED;
        (void)audit16_record(AUDIT16_EVENT_DENY);
        return -1;
    }
    if (channel >= DMA16_CHANNEL_CAP || dma16_channels[channel].count == 0U) {
        dma16_last_status = DMA16_STATUS_BADLEN;
        return -1;
    }
    if (dma16_channels[channel].active) {
        dma16_last_status = DMA16_STATUS_BUSY;
        return -1;
    }
    if (!dma16_range_ok(dma16_channels[channel].segment,
                       dma16_channels[channel].offset,
                       dma16_channels[channel].count)) {
        dma16_channels[channel].active = 0;
        dma16_last_status = DMA16_STATUS_RANGE;
        return -1;
    }
    dma16_channels[channel].active = 1;
    if (dma16_transfers < 0xFFFFU) {
        dma16_transfers = (uint16_t)(dma16_transfers + 1U);
    }
    dma16_channels[channel].active = 0;
    dma16_channels[channel].status = DMA16_STATUS_OK;
    dma16_last_status = DMA16_STATUS_OK;
    (void)audit16_record(AUDIT16_EVENT_DMA);
    return 0;
}

const struct dma16_channel *dma16_get(uint8_t channel) {
    if (channel >= DMA16_CHANNEL_CAP) {
        return 0;
    }
    return &dma16_channels[channel];
}

uint16_t audit16_checksum(const uint8_t *data, uint16_t len) {
    uint16_t sum = 0;
    uint16_t i;
    if (!data || len == 0U) {
        dma16_last_status = DMA16_STATUS_BADLEN;
        return 0;
    }
    if (priv16_is_user()) {
        dma16_last_status = DMA16_STATUS_DENIED;
        return 0;
    }
    for (i = 0; i < len; i++) {
        sum = (uint16_t)(sum + data[i]);
        sum = (uint16_t)((sum & 0xFFU) + (sum >> 8));
    }
    sum = (uint16_t)~sum;
    (void)audit16_record(AUDIT16_EVENT_CHECK);
    dma16_last_status = DMA16_STATUS_OK;
    return sum;
}

uint16_t audit16_event_count(void) {
    return audit16_events;
}

uint16_t audit16_last_event(void) {
    return audit16_last;
}

int dma16_self_test(void) {
    uint8_t buf[4];
    uint16_t sum;
    dma16_init();
    if (!dma16_range_ok(0x1000U, 0x0000U, 16U)) {
        return -1;
    }
    if (dma16_range_ok(0xFFFFU, 0xFFF0U, 32U)) {
        return -1;
    }
    if (dma16_setup(0U, 0x1000U, 0x0100U, 8U, DMA16_DIR_WRITE) != 0) {
        return -1;
    }
    if (dma16_start(0U) != 0 || dma16_transfer_count() == 0U) {
        return -1;
    }
    buf[0] = 0x01U;
    buf[1] = 0x02U;
    buf[2] = 0x03U;
    buf[3] = 0x04U;
    sum = audit16_checksum(buf, 4U);
    if (sum == 0U || audit16_event_count() == 0U) {
        return -1;
    }
    return 0;
}
