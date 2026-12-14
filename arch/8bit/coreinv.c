#include "coreinv.h"
#include "irq.h"
#include "sched.h"
#include "priv.h"
#include "blk.h"
#include "net.h"
#include "audit.h"
#include "ipc.h"
#include "term.h"
#include "video.h"

static uint8_t core8_last_status = CORE8_STATUS_OK;
static uint8_t core8_last_faults = 0;
static uint8_t core8_last_mask = 0;

static int core8_state_valid(uint8_t state) {
    return (state == SCHED8_STATE_IDLE ||
            state == SCHED8_STATE_READY ||
            state == SCHED8_STATE_RUNNING ||
            state == SCHED8_STATE_SLEEPING ||
            state == SCHED8_STATE_DONE ||
            state == SCHED8_STATE_BLOCKED) ? 1 : 0;
}

void core8_init(void) {
    core8_last_status = CORE8_STATUS_OK;
    core8_last_faults = 0;
    core8_last_mask = 0;
}

uint8_t core8_status(void) {
    return core8_last_status;
}

uint8_t core8_faults(void) {
    return core8_last_faults;
}

uint8_t core8_mask(void) {
    return core8_last_mask;
}

uint8_t core8_ok(void) {
    return (core8_last_faults == 0U && core8_last_status == CORE8_STATUS_OK) ? 1U : 0U;
}

int core8_check(void) {
    uint8_t faults = 0;
    uint8_t mask = 0;
    uint8_t i;
    uint8_t runnable;
    uint8_t sleeping;
    uint8_t running = 0;

    if (variant_bank_offset(variant_word_narrow(0x1A5U)) != (uint8_t)(0x1A5U & ARCH_ZERO_PAGE_LIMIT) ||
        variant_add8_sat(0xF0U, 0x20U) != ARCH_BYTE_MAX ||
        variant_add8_wrap(0xF0U, 0x20U) != 0x10U ||
        !variant_extent_ok(0ULL, 16ULL) ||
        variant_extent_ok(0ULL, ARCH_EXTENT_LIMIT + 1ULL)) {
        faults = (uint8_t)(faults + 1U);
    } else {
        mask = (uint8_t)(mask | CORE8_BIT_BANK);
    }

    if (IRQ8_COUNT != 8U || (irq8_pending_mask() & (uint8_t)~0xFFU) != 0U) {
        faults = (uint8_t)(faults + 1U);
    } else {
        mask = (uint8_t)(mask | CORE8_BIT_IRQ);
    }

    runnable = sched8_runnable_count();
    sleeping = sched8_sleeping_count();
    if (sched8_current() >= SCHED8_SLOT_COUNT ||
        runnable > SCHED8_SLOT_COUNT ||
        sleeping > SCHED8_SLOT_COUNT ||
        sched8_blocked_count() > SCHED8_SLOT_COUNT ||
        sched8_exited_count() > SCHED8_SLOT_COUNT ||
        sleeping > (uint8_t)(SCHED8_SLOT_COUNT - runnable)) {
        faults = (uint8_t)(faults + 1U);
    } else {
        for (i = 0; i < SCHED8_SLOT_COUNT; i++) {
            const struct sched8_task *task = sched8_task(i);
            if (!task || !core8_state_valid(task->state) || task->id != i) {
                faults = (uint8_t)(faults + 1U);
                break;
            }
            if (task->state == SCHED8_STATE_RUNNING) {
                running = (uint8_t)(running + 1U);
            }
        }
        if (running > 1U) {
            faults = (uint8_t)(faults + 1U);
        } else {
            mask = (uint8_t)(mask | CORE8_BIT_SCHED);
        }
    }

    if (priv8_mode() > PRIV8_USER ||
        (priv8_is_user() && priv8_port_allowed(0x01U)) ||
        (!priv8_is_user() && !priv8_bank_allowed(0x10U))) {
        faults = (uint8_t)(faults + 1U);
    } else {
        mask = (uint8_t)(mask | CORE8_BIT_PRIV);
    }

    if (blk8_sector_count() != BLK8_SECTOR_COUNT ||
        blk8_sector_bytes() != BLK8_SECTOR_BYTES ||
        blk8_status() > BLK8_STATUS_DIRTY) {
        faults = (uint8_t)(faults + 1U);
    } else {
        mask = (uint8_t)(mask | CORE8_BIT_BLK);
    }

    if (net8_frame_len() > NET8_FRAME_CAP ||
        net8_rx_count() > NET8_FRAME_CAP ||
        net8_tx_count() > NET8_FRAME_CAP ||
        net8_status() > NET8_STATUS_OVERRUN) {
        faults = (uint8_t)(faults + 1U);
    } else {
        mask = (uint8_t)(mask | CORE8_BIT_NET);
    }

    if (pwr8_state() > PWR8_LOW ||
        audit8_status() > AUDIT8_STATUS_BADARG ||
        audit8_last_event() > AUDIT8_EVENT_DENY) {
        faults = (uint8_t)(faults + 1U);
    } else {
        mask = (uint8_t)(mask | CORE8_BIT_AUDIT);
    }

    if (sync8_held() > 1U ||
        con8_echo() > CON8_ECHO_ON ||
        con8_verbosity() > CON8_VERB_LOUD ||
        ipc8_status() > IPC8_STATUS_HELD ||
        !term8_cursor_ok(term8_cursor_row(), term8_cursor_col()) ||
        vid8_cursor_row() >= VID8_ROWS ||
        vid8_cursor_col() >= VID8_COLS ||
        term8_hist_count() > TERM8_HIST_CAP) {
        faults = (uint8_t)(faults + 1U);
    } else {
        mask = (uint8_t)(mask | CORE8_BIT_IPC);
    }

    core8_last_faults = faults;
    core8_last_mask = mask;
    core8_last_status = (faults == 0U) ? CORE8_STATUS_OK : CORE8_STATUS_FAULT;
    return (faults == 0U) ? 0 : -1;
}

int inv8_run(void) {
    return core8_check();
}

int core8_self_test(void) {
    core8_init();
    priv8_enter_kernel();
    if (core8_check() != 0 || !core8_ok()) {
        return -1;
    }
    if (core8_mask() != (CORE8_BIT_BANK | CORE8_BIT_IRQ | CORE8_BIT_SCHED |
                         CORE8_BIT_PRIV | CORE8_BIT_BLK | CORE8_BIT_NET |
                         CORE8_BIT_AUDIT | CORE8_BIT_IPC)) {
        return -1;
    }
    if (inv8_run() != 0 || core8_faults() != 0U) {
        return -1;
    }
    return 0;
}
