#include "priv.h"
#include "irq.h"

static uint8_t priv8_current = PRIV8_KERNEL;
static uint8_t priv8_last_nr = 0;
static uint8_t priv8_last_a = 0;
static uint8_t priv8_last_st = PRIV8_STATUS_OK;
static uint8_t priv8_calls = 0;

void priv8_init(void) {
    priv8_current = PRIV8_KERNEL;
    priv8_last_nr = 0;
    priv8_last_a = 0;
    priv8_last_st = PRIV8_STATUS_OK;
    priv8_calls = 0;
}

uint8_t priv8_mode(void) {
    return priv8_current;
}

void priv8_enter_user(void) {
    priv8_current = PRIV8_USER;
}

void priv8_enter_kernel(void) {
    priv8_current = PRIV8_KERNEL;
}

int priv8_is_user(void) {
    return (priv8_current == PRIV8_USER) ? 1 : 0;
}

int priv8_port_allowed(uint8_t port) {
    if (priv8_current == PRIV8_KERNEL) {
        return 1;
    }
    return (port >= PRIV8_USER_PORT_MIN) ? 1 : 0;
}

int priv8_bank_allowed(uint8_t bank) {
    if (priv8_current == PRIV8_KERNEL) {
        return 1;
    }
    return (bank <= PRIV8_USER_BANK_MAX) ? 1 : 0;
}

int priv8_zero_page_allowed(uint8_t offset) {
    if (priv8_current == PRIV8_KERNEL) {
        return 1;
    }
    return (offset >= 0x80U) ? 1 : 0;
}

uint8_t priv8_syscall(uint8_t number, uint8_t arg) {
    uint8_t status = PRIV8_STATUS_OK;
    priv8_last_nr = number;
    priv8_last_a = arg;
    priv8_calls = variant_add8_sat(priv8_calls, 1U);
    switch (number) {
    case PRIV8_SYSCALL_NOP:
        status = PRIV8_STATUS_OK;
        break;
    case PRIV8_SYSCALL_GETMODE:
        status = priv8_current;
        break;
    case PRIV8_SYSCALL_YIELD:
        status = PRIV8_STATUS_OK;
        break;
    case PRIV8_SYSCALL_READ_PORT:
        if (!priv8_port_allowed(arg)) {
            status = PRIV8_STATUS_DENIED;
        } else {
            status = variant_mask8(arg);
        }
        break;
    case PRIV8_SYSCALL_WRITE_PORT:
        if (!priv8_port_allowed(arg)) {
            status = PRIV8_STATUS_DENIED;
        } else {
            irq8_set_bank_status(arg);
            status = PRIV8_STATUS_OK;
        }
        break;
    default:
        status = PRIV8_STATUS_BADNUM;
        break;
    }
    priv8_last_st = status;
    return status;
}

uint8_t priv8_last_number(void) {
    return priv8_last_nr;
}

uint8_t priv8_last_arg(void) {
    return priv8_last_a;
}

uint8_t priv8_last_status(void) {
    return priv8_last_st;
}

uint8_t priv8_syscall_count(void) {
    return priv8_calls;
}

int priv8_self_test(void) {
    priv8_init();
    if (priv8_is_user() || !priv8_port_allowed(0x01U)) {
        return -1;
    }
    priv8_enter_user();
    if (!priv8_is_user() || priv8_port_allowed(0x01U) || !priv8_port_allowed(0x20U)) {
        return -1;
    }
    if (priv8_zero_page_allowed(0x10U) || !priv8_zero_page_allowed(0x90U)) {
        return -1;
    }
    if (priv8_bank_allowed(0x10U) || !priv8_bank_allowed(0x02U)) {
        return -1;
    }
    if (priv8_syscall(PRIV8_SYSCALL_READ_PORT, 0x01U) != PRIV8_STATUS_DENIED) {
        return -1;
    }
    if (priv8_syscall(PRIV8_SYSCALL_GETMODE, 0U) != PRIV8_USER) {
        return -1;
    }
    priv8_enter_kernel();
    if (priv8_syscall(PRIV8_SYSCALL_NOP, 0U) != PRIV8_STATUS_OK) {
        return -1;
    }
    return 0;
}
