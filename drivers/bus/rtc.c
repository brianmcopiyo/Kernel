#include "rtc.h"

static uint64_t rtc_base_ticks = 0;
static uint32_t rtc_base_hz = 100U;
static uint64_t rtc_last_ticks = 0;
static struct rtc_wall_time rtc_wall;

void rtc_init(void) {
    rtc_base_ticks = 0;
    rtc_base_hz = 100U;
    rtc_last_ticks = 0;
    rtc_wall.second = 0;
    rtc_wall.minute = 0;
    rtc_wall.hour = 12;
    rtc_wall.day = 12;
    rtc_wall.month = 12;
    rtc_wall.year = 2026;
}

void rtc_set_base(uint64_t pit_ticks, uint32_t pit_hz) {
    rtc_base_ticks = pit_ticks;
    rtc_base_hz = (pit_hz == 0U) ? 100U : pit_hz;
    rtc_last_ticks = pit_ticks;
}

void rtc_advance_from_pit(uint64_t pit_ticks, uint32_t pit_hz) {
    uint64_t delta;
    uint64_t seconds;
    uint32_t hz = (pit_hz == 0U) ? rtc_base_hz : pit_hz;
    if (hz == 0U) {
        hz = 100U;
    }
    if (pit_ticks < rtc_last_ticks) {
        rtc_last_ticks = pit_ticks;
        return;
    }
    delta = pit_ticks - rtc_last_ticks;
    seconds = delta / (uint64_t)hz;
    if (seconds != 0ULL && seconds > (~0ULL / (uint64_t)hz)) {
        rtc_last_ticks = pit_ticks;
        return;
    }
    if (seconds == 0ULL) {
        return;
    }
    rtc_last_ticks = rtc_last_ticks + seconds * (uint64_t)hz;
    while (seconds > 0ULL) {
        rtc_wall.second = (uint8_t)(rtc_wall.second + 1U);
        if (rtc_wall.second >= 60U) {
            rtc_wall.second = 0;
            rtc_wall.minute = (uint8_t)(rtc_wall.minute + 1U);
            if (rtc_wall.minute >= 60U) {
                rtc_wall.minute = 0;
                rtc_wall.hour = (uint8_t)(rtc_wall.hour + 1U);
                if (rtc_wall.hour >= 24U) {
                    rtc_wall.hour = 0;
                    rtc_wall.day = (uint8_t)(rtc_wall.day + 1U);
                }
            }
        }
        seconds = seconds - 1ULL;
    }
}

uint64_t rtc_uptime_seconds(void) {
    uint32_t hz = (rtc_base_hz == 0U) ? 100U : rtc_base_hz;
    if (rtc_last_ticks < rtc_base_ticks) {
        return 0ULL;
    }
    return (rtc_last_ticks - rtc_base_ticks) / (uint64_t)hz;
}

void rtc_get_wall(struct rtc_wall_time *out) {
    if (!out) {
        return;
    }
    *out = rtc_wall;
}

int rtc_self_test(void) {
    struct rtc_wall_time wall;
    rtc_init();
    rtc_set_base(0ULL, 100U);
    rtc_advance_from_pit(200ULL, 100U);
    if (rtc_uptime_seconds() != 2ULL) {
        return -1;
    }
    rtc_get_wall(&wall);
    if (wall.second != 2U) {
        return -1;
    }
    return 0;
}
