#include "priv.h"
#include "interrupt.h"

static uint16_t priv16_current = PRIV16_SUPERVISOR;
static uint16_t priv16_last_nr = 0;
static uint16_t priv16_last_st = PRIV16_STATUS_OK;
static uint16_t priv16_calls = 0;

void priv16_init(void) {
    priv16_current = PRIV16_SUPERVISOR;
    priv16_last_nr = 0;
    priv16_last_st = PRIV16_STATUS_OK;
    priv16_calls = 0;
    interrupt16_set_vector(PRIV16_SERVICE_VECTOR, 0xF000U, 0x2100U);
}

uint16_t priv16_tier(void) {
    return priv16_current;
}

void priv16_enter_user(void) {
    priv16_current = PRIV16_USER;
}

void priv16_enter_supervisor(void) {
    priv16_current = PRIV16_SUPERVISOR;
}

int priv16_is_user(void) {
    return (priv16_current == PRIV16_USER) ? 1 : 0;
}

int priv16_segment_allowed(uint16_t segment, uint16_t offset) {
    if (!interrupt16_segment_limit_ok(segment, offset)) {
        return 0;
    }
    if (!interrupt16_linear_ok(variant_segment_address(segment, offset))) {
        return 0;
    }
    if (priv16_current == PRIV16_SUPERVISOR) {
        return 1;
    }
    if (segment >= 0xA000U) {
        return 0;
    }
    return 1;
}

int priv16_service_vector_ok(void) {
    struct interrupt16_entry entry = interrupt16_get_vector(PRIV16_SERVICE_VECTOR);
    return interrupt16_segment_limit_ok(entry.segment, entry.offset);
}

uint16_t priv16_syscall(uint16_t number, uint16_t arg0, uint16_t arg1) {
    uint16_t status = PRIV16_STATUS_OK;
    priv16_last_nr = number;
    priv16_calls = variant_offset16_add_sat(priv16_calls, 1U);
    switch (number) {
    case PRIV16_SYSCALL_NOP:
        status = PRIV16_STATUS_OK;
        break;
    case PRIV16_SYSCALL_GETTIER:
        status = priv16_current;
        break;
    case PRIV16_SYSCALL_FARCHECK:
        if (!priv16_segment_allowed(arg0, arg1)) {
            status = PRIV16_STATUS_BADSEG;
        } else {
            status = (uint16_t)(variant_segment_address(arg0, arg1) & 0xFFFFU);
        }
        break;
    case PRIV16_SYSCALL_READSEG:
        if (priv16_is_user() && arg0 >= 0xA000U) {
            status = PRIV16_STATUS_DENIED;
        } else if (!priv16_segment_allowed(arg0, arg1)) {
            status = PRIV16_STATUS_BADSEG;
        } else {
            status = interrupt16_vector_offset(PRIV16_SERVICE_VECTOR);
        }
        break;
    default:
        status = PRIV16_STATUS_BADNUM;
        break;
    }
    priv16_last_st = status;
    return status;
}

uint16_t priv16_last_number(void) {
    return priv16_last_nr;
}

uint16_t priv16_last_status(void) {
    return priv16_last_st;
}

uint16_t priv16_syscall_count(void) {
    return priv16_calls;
}

int priv16_self_test(void) {
    priv16_init();
    if (!priv16_service_vector_ok() || priv16_is_user()) {
        return -1;
    }
    priv16_enter_user();
    if (!priv16_is_user()) {
        return -1;
    }
    if (priv16_segment_allowed(0xA000U, 0x0000U)) {
        return -1;
    }
    if (!priv16_segment_allowed(0x07C0U, 0x0100U)) {
        return -1;
    }
    if (priv16_syscall(PRIV16_SYSCALL_FARCHECK, 0xFFFFU, 0xFFFFU) != PRIV16_STATUS_BADSEG) {
        return -1;
    }
    if (priv16_syscall(PRIV16_SYSCALL_GETTIER, 0U, 0U) != PRIV16_USER) {
        return -1;
    }
    priv16_enter_supervisor();
    if (priv16_syscall(PRIV16_SYSCALL_NOP, 0U, 0U) != PRIV16_STATUS_OK) {
        return -1;
    }
    return 0;
}
