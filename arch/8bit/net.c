#include "net.h"
#include "priv.h"

static uint8_t net8_rx[NET8_FRAME_CAP];
static uint8_t net8_tx[NET8_FRAME_CAP];
static uint8_t net8_rx_len = 0;
static uint8_t net8_tx_len = 0;
static uint8_t net8_rx_total = 0;
static uint8_t net8_tx_total = 0;
static uint8_t net8_lsr = NET8_LSR_THRE | NET8_LSR_TEMT;
static uint8_t net8_last_status = NET8_STATUS_OK;
static uint8_t net8_ticks = 0;
static uint8_t net8_cmds = 0;

static int net8_priv_ok(uint8_t bank) {
    if (priv8_is_user() && !priv8_bank_allowed(bank)) {
        net8_last_status = NET8_STATUS_DENIED;
        return 0;
    }
    if (priv8_is_user() && !priv8_port_allowed(0x3FU)) {
        net8_last_status = NET8_STATUS_DENIED;
        return 0;
    }
    return 1;
}

void net8_init(void) {
    uint8_t i;
    for (i = 0; i < NET8_FRAME_CAP; i++) {
        net8_rx[i] = 0;
        net8_tx[i] = 0;
    }
    net8_rx_len = 0;
    net8_tx_len = 0;
    net8_rx_total = 0;
    net8_tx_total = 0;
    net8_lsr = NET8_LSR_THRE | NET8_LSR_TEMT;
    net8_last_status = NET8_STATUS_OK;
    net8_ticks = 0;
    net8_cmds = 0;
}

uint8_t net8_rx_count(void) {
    return net8_rx_total;
}

uint8_t net8_tx_count(void) {
    return net8_tx_total;
}

uint8_t net8_frame_len(void) {
    return net8_rx_len;
}

uint8_t net8_line_status(void) {
    return net8_lsr;
}

uint8_t net8_status(void) {
    return net8_last_status;
}

uint8_t net8_uptime(void) {
    return net8_ticks;
}

uint8_t net8_command_count(void) {
    return net8_cmds;
}

int net8_length_ok(uint8_t length) {
    return (length > 0U && length <= NET8_FRAME_CAP) ? 1 : 0;
}

int net8_push_rx(uint8_t value) {
    if (!net8_priv_ok(0U)) {
        return -1;
    }
    if (net8_rx_len >= NET8_FRAME_CAP) {
        net8_lsr = (uint8_t)(net8_lsr | NET8_LSR_OE);
        net8_last_status = NET8_STATUS_OVERRUN;
        return -1;
    }
    if ((value & 0x80U) != 0U && net8_rx_len == 0U) {
        net8_lsr = (uint8_t)(net8_lsr | NET8_LSR_FE);
        net8_last_status = NET8_STATUS_FRAMING;
        return -1;
    }
    net8_rx[net8_rx_len] = value;
    net8_rx_len = variant_add8_sat(net8_rx_len, 1U);
    net8_rx_total = variant_add8_sat(net8_rx_total, 1U);
    net8_lsr = (uint8_t)(net8_lsr | NET8_LSR_DR);
    net8_last_status = NET8_STATUS_OK;
    return 0;
}

int net8_pop_rx(uint8_t *out) {
    uint8_t i;
    if (!net8_priv_ok(0U)) {
        return -1;
    }
    if (!out) {
        net8_last_status = NET8_STATUS_EMPTY;
        return -1;
    }
    if (net8_rx_len == 0U || net8_rx_len > NET8_FRAME_CAP) {
        net8_rx_len = 0;
        net8_last_status = NET8_STATUS_EMPTY;
        return -1;
    }
    *out = net8_rx[0];
    for (i = 1; i < net8_rx_len; i++) {
        net8_rx[i - 1U] = net8_rx[i];
    }
    net8_rx_len = (uint8_t)(net8_rx_len - 1U);
    if (net8_rx_len == 0U) {
        net8_lsr = (uint8_t)(net8_lsr & (uint8_t)~NET8_LSR_DR);
    }
    net8_last_status = NET8_STATUS_OK;
    return 0;
}

int net8_push_tx(uint8_t value) {
    if (!net8_priv_ok(1U)) {
        return -1;
    }
    if (net8_tx_len > NET8_FRAME_CAP) {
        net8_tx_len = NET8_FRAME_CAP;
    }
    if (net8_tx_len >= NET8_FRAME_CAP) {
        net8_last_status = NET8_STATUS_FULL;
        return -1;
    }
    net8_tx[net8_tx_len] = value;
    net8_tx_len = variant_add8_sat(net8_tx_len, 1U);
    net8_tx_total = variant_add8_sat(net8_tx_total, 1U);
    net8_lsr = (uint8_t)(net8_lsr & (uint8_t)~(NET8_LSR_THRE | NET8_LSR_TEMT));
    if (net8_tx_len < NET8_FRAME_CAP) {
        net8_lsr = (uint8_t)(net8_lsr | NET8_LSR_THRE);
    }
    net8_lsr = (uint8_t)(net8_lsr | NET8_LSR_TEMT);
    net8_last_status = NET8_STATUS_OK;
    return 0;
}

int net8_tick(void) {
    net8_ticks = variant_add8_sat(net8_ticks, 1U);
    net8_last_status = NET8_STATUS_OK;
    return 0;
}

int net8_command_step(void) {
    if (!net8_priv_ok(0U)) {
        return -1;
    }
    net8_cmds = variant_add8_sat(net8_cmds, 1U);
    net8_last_status = NET8_STATUS_OK;
    return 0;
}

const uint8_t *net8_frame(void) {
    return net8_rx;
}

int net8_self_test(void) {
    uint8_t value = 0;
    net8_init();
    if (net8_push_rx(0x41U) != 0) {
        return -1;
    }
    if (net8_pop_rx(&value) != 0 || value != 0x41U) {
        return -1;
    }
    if (net8_push_tx(0x42U) != 0 || net8_tx_count() == 0U) {
        return -1;
    }
    if (net8_tick() != 0 || net8_uptime() == 0U) {
        return -1;
    }
    if (net8_command_step() != 0 || net8_command_count() == 0U) {
        return -1;
    }
    if (net8_length_ok(0U) || !net8_length_ok(NET8_FRAME_CAP) || net8_length_ok((uint8_t)(NET8_FRAME_CAP + 1U))) {
        return -1;
    }
    return 0;
}
