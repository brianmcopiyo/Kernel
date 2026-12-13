#include "coreinv.h"
#include "interrupt.h"
#include "sched.h"
#include "priv.h"
#include "blk.h"
#include "net.h"
#include "dma.h"
#include "ipc.h"

static uint16_t core16_last_status = CORE16_STATUS_OK;
static uint16_t core16_last_faults = 0;
static uint16_t core16_last_mask = 0;

static int core16_state_valid(uint8_t state) {
    return (state == SCHED16_STATE_IDLE ||
            state == SCHED16_STATE_READY ||
            state == SCHED16_STATE_RUNNING ||
            state == SCHED16_STATE_SLEEPING ||
            state == SCHED16_STATE_DONE ||
            state == SCHED16_STATE_BLOCKED) ? 1 : 0;
}

void core16_init(void) {
    core16_last_status = CORE16_STATUS_OK;
    core16_last_faults = 0;
    core16_last_mask = 0;
}

uint16_t core16_status(void) {
    return core16_last_status;
}

uint16_t core16_faults(void) {
    return core16_last_faults;
}

uint16_t core16_mask(void) {
    return core16_last_mask;
}

uint16_t core16_ok(void) {
    return (core16_last_faults == 0U && core16_last_status == CORE16_STATUS_OK) ? 1U : 0U;
}

int core16_check(void) {
    uint16_t faults = 0;
    uint16_t mask = 0;
    uint8_t i;
    uint8_t running = 0;
    const struct sched16_task *task;

    if (!interrupt16_linear_ok(variant_cs_ip(0x07C0U, 0x0000U)) ||
        !interrupt16_segment_limit_ok(0x07C0U, 0x0000U) ||
        interrupt16_linear_ok(0x100000U) ||
        variant_segment_address(0xFFFFU, 0x000FU) > ARCH_REAL_LIMIT ||
        !variant_extent_ok(0ULL, 32ULL)) {
        faults = (uint16_t)(faults + 1U);
    } else {
        mask = (uint16_t)(mask | CORE16_BIT_SEG);
    }

    if (interrupt16_vector_count() != INTERRUPT16_VECTOR_COUNT ||
        !interrupt16_segment_limit_ok(interrupt16_vector_segment(0),
                                      interrupt16_vector_offset(0))) {
        faults = (uint16_t)(faults + 1U);
    } else {
        mask = (uint16_t)(mask | CORE16_BIT_IVT);
    }

    if (sched16_current() >= SCHED16_TASK_COUNT ||
        sched16_runnable_count() > SCHED16_TASK_COUNT ||
        sched16_sleeping_count() > SCHED16_TASK_COUNT) {
        faults = (uint16_t)(faults + 1U);
    } else {
        for (i = 0; i < SCHED16_TASK_COUNT; i++) {
            task = sched16_task(i);
            if (!task || !core16_state_valid(task->state) || task->id != i) {
                faults = (uint16_t)(faults + 1U);
                break;
            }
            if (task->state == SCHED16_STATE_RUNNING) {
                if (!interrupt16_segment_limit_ok(task->cs, task->ip) ||
                    !interrupt16_segment_limit_ok(task->ss, task->sp)) {
                    faults = (uint16_t)(faults + 1U);
                    break;
                }
                running = (uint8_t)(running + 1U);
            }
        }
        if (running > 1U) {
            faults = (uint16_t)(faults + 1U);
        } else {
            mask = (uint16_t)(mask | CORE16_BIT_SCHED);
        }
    }

    if (priv16_tier() > PRIV16_USER ||
        !priv16_service_vector_ok() ||
        (priv16_is_user() && priv16_segment_allowed(0xA000U, 0x0000U))) {
        faults = (uint16_t)(faults + 1U);
    } else {
        mask = (uint16_t)(mask | CORE16_BIT_PRIV);
    }

    if (blk16_sector_count() != BLK16_SECTOR_COUNT ||
        blk16_sector_bytes() != BLK16_SECTOR_BYTES ||
        !blk16_offset_ok(0U) ||
        blk16_offset_ok(BLK16_SECTOR_BYTES) ||
        blk16_status() > BLK16_STATUS_DIRTY) {
        faults = (uint16_t)(faults + 1U);
    } else {
        mask = (uint16_t)(mask | CORE16_BIT_BLK);
    }

    if (net16_frame_length() > NET16_FRAME_CAP ||
        net16_status() > NET16_STATUS_EMPTY) {
        faults = (uint16_t)(faults + 1U);
    } else {
        mask = (uint16_t)(mask | CORE16_BIT_NET);
    }

    if (dma16_channel_count() != DMA16_CHANNEL_CAP ||
        dma16_status() > DMA16_STATUS_BUSY ||
        dma16_range_ok(0xFFFFU, 0x0010U, 1U) ||
        !dma16_range_ok(0x1000U, 0x0000U, 16U)) {
        faults = (uint16_t)(faults + 1U);
    } else {
        mask = (uint16_t)(mask | CORE16_BIT_DMA);
    }

    if (ipc16_count() > IPC16_SLOT_CAP ||
        ipc16_depth() != IPC16_SLOT_CAP ||
        sync16_mutex_held() > SYNC16_HELD ||
        tty16_mode() > TTY16_MODE_COOKED ||
        tty16_echo() > TTY16_ECHO_ON ||
        tty16_cols() == 0U || tty16_cols() > 132U ||
        !ipc16_range_ok(0x1000U, 0x0000U, 8U) ||
        ipc16_range_ok(0xFFFFU, 0xFFF0U, 32U)) {
        faults = (uint16_t)(faults + 1U);
    } else {
        mask = (uint16_t)(mask | CORE16_BIT_IPC);
    }

    core16_last_faults = faults;
    core16_last_mask = mask;
    core16_last_status = (faults == 0U) ? CORE16_STATUS_OK : CORE16_STATUS_FAULT;
    return (faults == 0U) ? 0 : -1;
}

int inv16_run(void) {
    return core16_check();
}

int core16_self_test(void) {
    core16_init();
    priv16_enter_supervisor();
    if (core16_check() != 0 || !core16_ok()) {
        return -1;
    }
    if (core16_mask() != (CORE16_BIT_SEG | CORE16_BIT_IVT | CORE16_BIT_SCHED |
                          CORE16_BIT_PRIV | CORE16_BIT_BLK | CORE16_BIT_NET |
                          CORE16_BIT_DMA | CORE16_BIT_IPC)) {
        return -1;
    }
    if (inv16_run() != 0 || core16_faults() != 0U) {
        return -1;
    }
    return 0;
}
