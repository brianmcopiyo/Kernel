#include "coreinv.h"
#include "sched.h"
#include "syscall.h"
#include "dma.h"
#include "audit.h"
#include "ipc.h"
#include "syncprim.h"
#include "smp.h"
#include "../block/queue.h"
#include "../net/diag.h"
#include "../drivers/bus/bus.h"
#include "../drivers/bus/rtc.h"
#include "../drivers/devreg.h"
#include "../arch/variant.h"

static uint32_t coreinv_last_status = COREINV_STATUS_OK;
static uint32_t coreinv_last_faults = 0;
static uint32_t coreinv_last_mask = 0;

static int coreinv_state_valid(uint32_t state) {
    return (state == SCHED_STATE_IDLE ||
            state == SCHED_STATE_READY ||
            state == SCHED_STATE_RUNNING ||
            state == SCHED_STATE_SLEEPING ||
            state == SCHED_STATE_BLOCKED ||
            state == SCHED_STATE_DONE ||
            state == SCHED_STATE_CREATED ||
            state == SCHED_STATE_ZOMBIE) ? 1 : 0;
}

void coreinv_init(void) {
    coreinv_last_status = COREINV_STATUS_OK;
    coreinv_last_faults = 0;
    coreinv_last_mask = 0;
}

uint32_t coreinv_status(void) {
    return coreinv_last_status;
}

uint32_t coreinv_faults(void) {
    return coreinv_last_faults;
}

uint32_t coreinv_mask(void) {
    return coreinv_last_mask;
}

uint32_t coreinv_ok(void) {
    return (coreinv_last_faults == 0U && coreinv_last_status == COREINV_STATUS_OK) ? 1U : 0U;
}

int coreinv_check(void) {
    uint32_t faults = 0;
    uint32_t mask = 0;
    uint32_t i;
    uint32_t running = 0;
    const struct sched_task *task;
    struct net_diag_stats net_stats;
    struct bus_diag_info bus_info;
    struct console_session session;

    if (sched_current() >= SCHED_TASK_COUNT ||
        sched_runnable_count() > SCHED_TASK_COUNT ||
        sched_sleeping_count() > SCHED_TASK_COUNT) {
        faults = faults + 1U;
    } else {
        for (i = 0; i < SCHED_TASK_COUNT; i++) {
            task = sched_task(i);
            if (!task || !coreinv_state_valid(task->state) || task->id != i) {
                faults = faults + 1U;
                break;
            }
            if (task->state == SCHED_STATE_RUNNING) {
                running = running + 1U;
            }
        }
        if (running > SMP_MAX_CPUS) {
            faults = faults + 1U;
        } else {
            mask = mask | COREINV_BIT_SCHED;
        }
    }

    {
        uint32_t saved_ring = syscall_ring();
        int kernel_ptr_ok;
        int user_ptr_ok;
        syscall_enter_user();
        kernel_ptr_ok = syscall_user_pointer_ok(0xffffffff80000000ULL, 16ULL);
        user_ptr_ok = syscall_user_pointer_ok(0x0000000000400000ULL, 16ULL);
        if (saved_ring == SYSCALL_RING0) {
            syscall_enter_kernel();
        } else {
            syscall_enter_user();
        }
        if ((saved_ring != SYSCALL_RING0 && saved_ring != SYSCALL_RING3) ||
            syscall_get_rsp0() == 0ULL ||
            kernel_ptr_ok ||
            !user_ptr_ok ||
            !variant_canonical_addr_ok(0xffffffff80000000ULL) ||
            !variant_kernel_base_ok(0xffffffff80000000ULL)) {
            faults = faults + 1U;
        } else {
            mask = mask | COREINV_BIT_SYSCALL;
        }
    }

    if (block_queue_depth() > BLOCK_QUEUE_CAP) {
        faults = faults + 1U;
    } else {
        uint32_t block_bad = 0;
        for (i = 0; i < block_queue_depth() && i < BLOCK_QUEUE_CAP; i++) {
            const struct block_queue_request *req = block_queue_get(i);
            if (!req ||
                (req->state != BLOCK_QUEUE_STATE_IDLE &&
                 req->state != BLOCK_QUEUE_STATE_PENDING &&
                 req->state != BLOCK_QUEUE_STATE_DONE &&
                 req->state != BLOCK_QUEUE_STATE_ERROR)) {
                block_bad = 1;
                break;
            }
        }
        if (block_bad) {
            faults = faults + 1U;
        } else {
            mask = mask | COREINV_BIT_BLOCK;
        }
    }

    net_diag_get_stats(&net_stats);
    bus_diag_get(&bus_info);
    if (net_diag_socket_count() > NET_DIAG_SOCKET_CAP ||
        net_stats.socket_count > NET_DIAG_SOCKET_CAP ||
        bus_info.scan_status > 1U) {
        faults = faults + 1U;
    } else {
        mask = mask | COREINV_BIT_NET;
        (void)rtc_uptime_seconds();
    }

    if (dma_ring_depth() > DMA_RING_CAP ||
        dma_pending_count() > DMA_RING_CAP ||
        (dma_power_state() != PWR_STATE_S0 &&
         dma_power_state() != PWR_STATE_S1 &&
         dma_power_state() != PWR_STATE_S3 &&
         dma_power_state() != PWR_STATE_S5)) {
        faults = faults + 1U;
    } else {
        mask = mask | COREINV_BIT_DMA;
    }

    if (audit_count() > AUDIT_RING_CAP ||
        audit_next_stamp() < audit_count()) {
        faults = faults + 1U;
    } else {
        mask = mask | COREINV_BIT_AUDIT;
    }

    if (ipc_channel_count() > IPC_CHANNEL_CAP ||
        ipc_queued_count() > IPC_QUEUE_CAP ||
        sync_mutex_contention_total() > 0xFFFFFFFFFFFFULL) {
        faults = faults + 1U;
    } else {
        mask = mask | COREINV_BIT_IPC;
    }

    console_session_get(&session);
    if (devreg_count() > DEVREG_CAP ||
        session.echo > 1U ||
        session.verbosity > 2U ||
        session.cols == 0U || session.cols > 256U) {
        faults = faults + 1U;
    } else {
        mask = mask | COREINV_BIT_DRV;
    }

    coreinv_last_faults = faults;
    coreinv_last_mask = mask;
    coreinv_last_status = (faults == 0U) ? COREINV_STATUS_OK : COREINV_STATUS_FAULT;
    return (faults == 0U) ? 0 : -1;
}

int inv_run(void) {
    return coreinv_check();
}

int coreinv_self_test(void) {
    coreinv_init();
    syscall_enter_kernel();
    if (coreinv_check() != 0 || !coreinv_ok()) {
        return -1;
    }
    if (coreinv_mask() != (COREINV_BIT_SCHED | COREINV_BIT_SYSCALL | COREINV_BIT_BLOCK |
                           COREINV_BIT_NET | COREINV_BIT_DMA | COREINV_BIT_AUDIT |
                           COREINV_BIT_IPC | COREINV_BIT_DRV)) {
        return -1;
    }
    if (inv_run() != 0 || coreinv_faults() != 0U) {
        return -1;
    }
    return 0;
}
