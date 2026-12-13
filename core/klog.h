#ifndef CORE_KLOG_H
#define CORE_KLOG_H

#include <stdint.h>

#define KLOG_CAP 64U
#define KLOG_TAG_LEN 8U

#define KLOG_LEVEL_INFO 0U
#define KLOG_LEVEL_DEBUG 1U
#define KLOG_LEVEL_WARN 2U
#define KLOG_LEVEL_ERROR 3U

#define KLOG_STATUS_OK 0U
#define KLOG_STATUS_FULL 1U
#define KLOG_STATUS_RANGE 2U

struct klog_entry {
    uint32_t level;
    uint32_t code;
    uint64_t uptime_sec;
    uint64_t pit_ticks;
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
    char tag[KLOG_TAG_LEN];
    uint8_t used;
};

struct klog_state {
    uint32_t count;
    uint32_t dropped;
    uint32_t sequence;
    uint32_t last_level;
    uint32_t status;
};

void klog_init(void);
uint32_t klog_count(void);
uint32_t klog_dropped(void);
uint32_t klog_sequence(void);
uint32_t klog_last_level(void);
uint32_t klog_status(void);
int klog_write(uint32_t level, uint32_t code, const char *tag);
const struct klog_entry *klog_get(uint32_t index);
const struct klog_state *klog_get_state(void);
int klog_self_test(void);

#endif
