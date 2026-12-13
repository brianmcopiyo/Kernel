#ifndef ARCH_8BIT_AUDIT_H
#define ARCH_8BIT_AUDIT_H

#include <stdint.h>
#include "width.h"

#define PWR8_ACTIVE 0U
#define PWR8_IDLE 1U
#define PWR8_LOW 2U

#define AUDIT8_EVENT_NONE 0U
#define AUDIT8_EVENT_POWER 1U
#define AUDIT8_EVENT_CHECK 2U
#define AUDIT8_EVENT_DENY 3U

#define AUDIT8_STATUS_OK 0U
#define AUDIT8_STATUS_DENIED 1U
#define AUDIT8_STATUS_BADARG 2U
#define AUDIT8_DATA_CAP 16U

void audit8_init(void);
uint8_t pwr8_state(void);
int pwr8_enter_idle(void);
int pwr8_enter_low(void);
int pwr8_enter_active(void);
uint8_t audit8_checksum(const uint8_t *data, uint8_t len);
uint8_t audit8_event_count(void);
uint8_t audit8_last_event(void);
uint8_t audit8_status(void);
int audit8_record(uint8_t event);
int audit8_self_test(void);

#endif
