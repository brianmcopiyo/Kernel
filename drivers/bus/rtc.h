#ifndef DRIVERS_BUS_RTC_H
#define DRIVERS_BUS_RTC_H

#include <stdint.h>

struct rtc_wall_time {
    uint8_t second;
    uint8_t minute;
    uint8_t hour;
    uint8_t day;
    uint8_t month;
    uint16_t year;
};

void rtc_init(void);
void rtc_set_base(uint64_t pit_ticks, uint32_t pit_hz);
void rtc_advance_from_pit(uint64_t pit_ticks, uint32_t pit_hz);
uint64_t rtc_uptime_seconds(void);
void rtc_get_wall(struct rtc_wall_time *out);
int rtc_self_test(void);

#endif
