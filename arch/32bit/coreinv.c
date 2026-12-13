#include "coreinv.h"
#include "interrupt.h"
#include "sched.h"
#include "priv.h"
#include "blk.h"
#include "net.h"
#include "dma.h"
#include "ipc.h"

static uint32_t core32_last_status = CORE32_STATUS_OK;
static uint32_t core32_last_faults = 0;
static uint32_t core32_last_mask = 0;

static int core32_state_valid(uint8_t state) {
    return (state == SCHED32_STATE_IDLE ||
            state == SCHED32_STATE_READY ||
            state == SCHED32_STATE_RUNNING ||
            state == SCHED32_STATE_SLEEPING ||
            state == SCHED32_STATE_BLOCKED ||
            state == SCHED32_STATE_DONE ||
            state == SCHED32_STATE_CREATED ||
            state == SCHED32_STATE_ZOMBIE) ? 1 : 0;
}

void core32_init(void) {
    core32_last_status = CORE32_STATUS_OK;
    core32_last_faults = 0;
    core32_last_mask = 0;
}

uint32_t core32_status(void) {
    return core32_last_status;
}

uint32_t core32_faults(void) {
    return core32_last_faults;
}

uint32_t core32_mask(void) {
    return core32_last_mask;
}

uint32_t core32_ok(void) {
    return (core32_last_faults == 0U && core32_last_status == CORE32_STATUS_OK) ? 1U : 0U;
}

int core32_check(void) {
    uint32_t faults = 0;
    uint32_t mask = 0;
    uint8_t i;
    uint8_t running = 0;
    const struct sched32_task *task;
    arch_addr_t sample = 0xC0001234U;
    arch_descriptor_t gate;

    if (variant_page_align(sample) != (sample & ARCH_PAGE_MASK) ||
        variant_page_dir_index(sample) > ARCH_PAGE_INDEX_MASK ||
        variant_page_table_index(sample) > ARCH_PAGE_INDEX_MASK ||
        variant_page_offset32(sample) > ARCH_PAGE_OFFSET_MASK ||
        !variant_extent_ok(ARCH_KERNEL_BASE, (uint64_t)ARCH_PAGE_SIZE) ||
        variant_extent_ok(ARCH_KERNEL_BASE, 0ULL)) {
        faults = faults + 1U;
    } else {
        mask = mask | CORE32_BIT_PAGE;
    }

    if (interrupt32_gate_count() != INTERRUPT32_VECTOR_COUNT ||
        interrupt32_get_esp0() == 0U) {
        faults = faults + 1U;
    } else {
        gate = interrupt32_get_gate(EXC32_PF);
        if (!interrupt32_gate_present(gate) ||
            !interrupt32_gate_is_interrupt(interrupt32_get_gate(EXC32_DE))) {
            faults = faults + 1U;
        } else {
            mask = mask | CORE32_BIT_GATE;
        }
    }

    if (sched32_current() >= SCHED32_TASK_COUNT ||
        sched32_runnable_count() > SCHED32_TASK_COUNT ||
        sched32_sleeping_count() > SCHED32_TASK_COUNT) {
        faults = faults + 1U;
    } else {
        for (i = 0; i < SCHED32_TASK_COUNT; i++) {
            task = sched32_task(i);
            if (!task || !core32_state_valid(task->state) || task->id != i) {
                faults = faults + 1U;
                break;
            }
            if (task->state == SCHED32_STATE_RUNNING) {
                if (task->esp0 != 0U && (task->esp0 & ARCH_PAGE_OFFSET_MASK) != 0U) {
                    faults = faults + 1U;
                    break;
                }
                running = (uint8_t)(running + 1U);
            }
        }
        if (running > 1U) {
            faults = faults + 1U;
        } else {
            mask = mask | CORE32_BIT_SCHED;
        }
    }

    if (priv32_ring() != PRIV32_RING0 && priv32_ring() != PRIV32_RING3) {
        faults = faults + 1U;
    } else if (priv32_is_user() && priv32_address_user_ok(0xC0001000U)) {
        faults = faults + 1U;
    } else if (priv32_get_esp0() == 0U) {
        faults = faults + 1U;
    } else {
        mask = mask | CORE32_BIT_PRIV;
    }

    if (blk32_queue_depth() > BLK32_QUEUE_CAP ||
        blk32_sector_bytes() != BLK32_SECTOR_BYTES ||
        fs32_entry_count() > FS32_ENTRY_CAP ||
        blk32_status() > BLK32_STATUS_NOTFOUND) {
        faults = faults + 1U;
    } else {
        mask = mask | CORE32_BIT_BLK;
    }

    if (net32_ring_depth() > NET32_RING_CAP ||
        net32_socket_count() > NET32_SOCKET_CAP ||
        net32_status() > NET32_STATUS_NOSOCK) {
        faults = faults + 1U;
    } else {
        mask = mask | CORE32_BIT_NET;
    }

    if (dma32_ring_depth() > DMA32_RING_CAP ||
        dma32_pending() > DMA32_RING_CAP ||
        audit32_count() > AUDIT32_RING_CAP ||
        (pwr32_state() != PWR32_S0 && pwr32_state() != PWR32_S1 && pwr32_state() != PWR32_S3)) {
        faults = faults + 1U;
    } else {
        mask = mask | CORE32_BIT_DMA;
    }

    if (ipc32_count() > IPC32_RING_CAP ||
        ipc32_depth() != IPC32_RING_CAP ||
        sync32_mutex_held() > SYNC32_HELD ||
        drv32_count() > DRV32_SLOT_CAP ||
        ipc32_status() > IPC32_STATUS_DENIED) {
        faults = faults + 1U;
    } else {
        mask = mask | CORE32_BIT_IPC;
    }

    core32_last_faults = faults;
    core32_last_mask = mask;
    core32_last_status = (faults == 0U) ? CORE32_STATUS_OK : CORE32_STATUS_FAULT;
    return (faults == 0U) ? 0 : -1;
}

int inv32_run(void) {
    return core32_check();
}

int core32_self_test(void) {
    core32_init();
    priv32_enter_kernel();
    if (core32_check() != 0 || !core32_ok()) {
        return -1;
    }
    if (core32_mask() != (CORE32_BIT_PAGE | CORE32_BIT_GATE | CORE32_BIT_SCHED |
                          CORE32_BIT_PRIV | CORE32_BIT_BLK | CORE32_BIT_NET |
                          CORE32_BIT_DMA | CORE32_BIT_IPC)) {
        return -1;
    }
    if (inv32_run() != 0 || core32_faults() != 0U) {
        return -1;
    }
    return 0;
}
