#include "audit.h"
#include "priv.h"

static uint8_t pwr8_mode = PWR8_ACTIVE;
static uint8_t audit8_events = 0;
static uint8_t audit8_last = AUDIT8_EVENT_NONE;
static uint8_t audit8_last_status = AUDIT8_STATUS_OK;

static int audit8_priv_ok(uint8_t bank) {
    if (priv8_is_user() && !priv8_bank_allowed(bank)) {
        audit8_last_status = AUDIT8_STATUS_DENIED;
        return 0;
    }
    return 1;
}

int audit8_record(uint8_t event) {
    if (event > AUDIT8_EVENT_DENY) {
        audit8_last_status = AUDIT8_STATUS_BADARG;
        return -1;
    }
    if (priv8_is_user() && event == AUDIT8_EVENT_DENY) {
        audit8_last_status = AUDIT8_STATUS_DENIED;
        return -1;
    }
    audit8_last = event;
    audit8_events = variant_add8_sat(audit8_events, 1U);
    audit8_last_status = AUDIT8_STATUS_OK;
    return 0;
}

void audit8_init(void) {
    pwr8_mode = PWR8_ACTIVE;
    audit8_events = 0;
    audit8_last = AUDIT8_EVENT_NONE;
    audit8_last_status = AUDIT8_STATUS_OK;
}

uint8_t pwr8_state(void) {
    return pwr8_mode;
}

int pwr8_enter_idle(void) {
    if (!audit8_priv_ok(0U)) {
        return -1;
    }
    if (pwr8_mode != PWR8_ACTIVE && pwr8_mode != PWR8_IDLE) {
        audit8_last_status = AUDIT8_STATUS_BADARG;
        return -1;
    }
    pwr8_mode = PWR8_IDLE;
    (void)audit8_record(AUDIT8_EVENT_POWER);
    audit8_last_status = AUDIT8_STATUS_OK;
    return 0;
}

int pwr8_enter_low(void) {
    if (!audit8_priv_ok(0U)) {
        return -1;
    }
    if (pwr8_mode != PWR8_IDLE && pwr8_mode != PWR8_LOW) {
        audit8_last_status = AUDIT8_STATUS_BADARG;
        return -1;
    }
    pwr8_mode = PWR8_LOW;
    (void)audit8_record(AUDIT8_EVENT_POWER);
    audit8_last_status = AUDIT8_STATUS_OK;
    return 0;
}

int pwr8_enter_active(void) {
    if (!audit8_priv_ok(0U)) {
        return -1;
    }
    pwr8_mode = PWR8_ACTIVE;
    (void)audit8_record(AUDIT8_EVENT_POWER);
    audit8_last_status = AUDIT8_STATUS_OK;
    return 0;
}

uint8_t audit8_checksum(const uint8_t *data, uint8_t len) {
    uint8_t sum = 0;
    uint8_t i;
    if (!data || len == 0U || len > AUDIT8_DATA_CAP) {
        audit8_last_status = AUDIT8_STATUS_BADARG;
        return 0;
    }
    if (!audit8_priv_ok(1U)) {
        return 0;
    }
    for (i = 0; i < len; i++) {
        sum = (uint8_t)(sum ^ data[i]);
    }
    (void)audit8_record(AUDIT8_EVENT_CHECK);
    audit8_last_status = AUDIT8_STATUS_OK;
    return sum;
}

uint8_t audit8_event_count(void) {
    return audit8_events;
}

uint8_t audit8_last_event(void) {
    return audit8_last;
}

uint8_t audit8_status(void) {
    return audit8_last_status;
}

int audit8_self_test(void) {
    uint8_t buf[4];
    uint8_t sum;
    audit8_init();
    buf[0] = 0x11U;
    buf[1] = 0x22U;
    buf[2] = 0x33U;
    buf[3] = 0x44U;
    if (pwr8_enter_idle() != 0 || pwr8_state() != PWR8_IDLE) {
        return -1;
    }
    if (pwr8_enter_active() != 0 || pwr8_state() != PWR8_ACTIVE) {
        return -1;
    }
    sum = audit8_checksum(buf, 4U);
    if (sum != (uint8_t)(0x11U ^ 0x22U ^ 0x33U ^ 0x44U)) {
        return -1;
    }
    if (audit8_event_count() == 0U) {
        return -1;
    }
    if (audit8_record(0xFFU) == 0) {
        return -1;
    }
    return 0;
}
