#include "klog.h"
#include "../drivers/bus/rtc.h"
#include "../arch/x86_64/pit.h"

static struct klog_entry klog_ring[KLOG_CAP];
static struct klog_state klog_st;
static uint32_t klog_head = 0;

static void klog_copy_tag(char *dst, const char *tag) {
    uint32_t i = 0;
    if (!tag) {
        dst[0] = '\0';
        return;
    }
    while (tag[i] != '\0' && i + 1U < KLOG_TAG_LEN) {
        dst[i] = tag[i];
        i++;
    }
    dst[i] = '\0';
}

void klog_init(void) {
    uint32_t i;
    for (i = 0; i < KLOG_CAP; i++) {
        klog_ring[i].used = 0;
        klog_ring[i].level = 0;
        klog_ring[i].code = 0;
        klog_ring[i].uptime_sec = 0;
        klog_ring[i].pit_ticks = 0;
        klog_ring[i].year = 0;
        klog_ring[i].month = 0;
        klog_ring[i].day = 0;
        klog_ring[i].hour = 0;
        klog_ring[i].minute = 0;
        klog_ring[i].second = 0;
        klog_ring[i].tag[0] = '\0';
    }
    klog_head = 0;
    klog_st.count = 0;
    klog_st.dropped = 0;
    klog_st.sequence = 0;
    klog_st.last_level = KLOG_LEVEL_INFO;
    klog_st.status = KLOG_STATUS_OK;
}

uint32_t klog_count(void) {
    return klog_st.count;
}

uint32_t klog_dropped(void) {
    return klog_st.dropped;
}

uint32_t klog_sequence(void) {
    return klog_st.sequence;
}

uint32_t klog_last_level(void) {
    return klog_st.last_level;
}

uint32_t klog_status(void) {
    return klog_st.status;
}

int klog_write(uint32_t level, uint32_t code, const char *tag) {
    struct rtc_wall_time wall;
    struct klog_entry *entry;
    if (level > KLOG_LEVEL_ERROR) {
        klog_st.status = KLOG_STATUS_RANGE;
        return -1;
    }
    if (klog_head >= KLOG_CAP) {
        klog_head = 0;
    }
    if (klog_st.count >= KLOG_CAP) {
        klog_st.dropped = (uint32_t)(klog_st.dropped + 1U);
        klog_st.status = KLOG_STATUS_FULL;
    }
    entry = &klog_ring[klog_head];
    klog_head = (klog_head + 1U) % KLOG_CAP;
    if (klog_st.count < KLOG_CAP) {
        klog_st.count = (uint32_t)(klog_st.count + 1U);
    }
    klog_st.sequence = (uint32_t)(klog_st.sequence + 1U);
    klog_st.last_level = level;
    entry->level = level;
    entry->code = code;
    entry->uptime_sec = rtc_uptime_seconds();
    entry->pit_ticks = pit_get_ticks();
    rtc_get_wall(&wall);
    entry->year = wall.year;
    entry->month = wall.month;
    entry->day = wall.day;
    entry->hour = wall.hour;
    entry->minute = wall.minute;
    entry->second = wall.second;
    klog_copy_tag(entry->tag, tag);
    entry->used = 1U;
    if (klog_st.status != KLOG_STATUS_FULL) {
        klog_st.status = KLOG_STATUS_OK;
    }
    return 0;
}

const struct klog_entry *klog_get(uint32_t index) {
    uint32_t start;
    uint32_t pos;
    if (index >= klog_st.count) {
        return 0;
    }
    if (klog_st.count < KLOG_CAP) {
        pos = index;
    } else {
        start = klog_head;
        pos = (start + index) % KLOG_CAP;
    }
    if (!klog_ring[pos].used) {
        return 0;
    }
    return &klog_ring[pos];
}

const struct klog_state *klog_get_state(void) {
    return &klog_st;
}

int klog_self_test(void) {
    const struct klog_entry *entry;
    klog_init();
    if (klog_write(KLOG_LEVEL_INFO, 1U, "boot") != 0) {
        return -1;
    }
    if (klog_write(KLOG_LEVEL_WARN, 2U, "term") != 0) {
        return -1;
    }
    if (klog_count() != 2U || klog_last_level() != KLOG_LEVEL_WARN) {
        return -1;
    }
    entry = klog_get(0U);
    if (!entry || entry->level != KLOG_LEVEL_INFO || entry->code != 1U) {
        return -1;
    }
    if (klog_write(KLOG_LEVEL_ERROR + 1U, 0U, "bad") == 0) {
        return -1;
    }
    return 0;
}
