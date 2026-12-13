#include "termdiag.h"
#include "sched.h"
#include "smp.h"
#include "memory.h"
#include "klog.h"
#include "../fs/vfs.h"
#include "../net/net.h"
#include "../arch/x86_64/pit.h"

static struct termdiag_snapshot termdiag_cur;

void termdiag_init(void) {
    termdiag_cur.tasks = 0;
    termdiag_cur.cpus = 1;
    termdiag_cur.ticks = 0;
    termdiag_cur.mem_used = 0;
    termdiag_cur.mem_free = 0;
    termdiag_cur.files = 0;
    termdiag_cur.net_ready = 0;
    termdiag_cur.log_count = 0;
    termdiag_refresh();
}

void termdiag_refresh(void) {
    uint32_t i;
    uint32_t pools = mem_pool_count();
    termdiag_cur.tasks = sched_runnable_count() + 1U;
    termdiag_cur.cpus = smp_cpu_count();
    if (termdiag_cur.cpus == 0U) {
        termdiag_cur.cpus = 1U;
    }
    termdiag_cur.ticks = pit_get_ticks();
    termdiag_cur.mem_used = 0;
    termdiag_cur.mem_free = 0;
    for (i = 0; i < pools; i++) {
        const mem_pool_t *pool = mem_get_pool(i);
        if (!pool) {
            continue;
        }
        termdiag_cur.mem_used += pool->used_bytes;
        termdiag_cur.mem_free += pool->free_bytes;
    }
    termdiag_cur.files = vfs_is_mounted() ? (uint32_t)vfs_entry_count() : 0U;
    termdiag_cur.net_ready = net_ready() ? 1U : 0U;
    termdiag_cur.log_count = klog_count();
}

uint32_t termdiag_tasks(void) {
    termdiag_refresh();
    return termdiag_cur.tasks;
}

uint32_t termdiag_cpus(void) {
    termdiag_refresh();
    return termdiag_cur.cpus;
}

uint64_t termdiag_ticks(void) {
    termdiag_refresh();
    return termdiag_cur.ticks;
}

uint64_t termdiag_mem_used(void) {
    termdiag_refresh();
    return termdiag_cur.mem_used;
}

uint32_t termdiag_files(void) {
    termdiag_refresh();
    return termdiag_cur.files;
}

uint32_t termdiag_net_ready(void) {
    termdiag_refresh();
    return termdiag_cur.net_ready;
}

const struct termdiag_snapshot *termdiag_get(void) {
    termdiag_refresh();
    return &termdiag_cur;
}

int termdiag_self_test(void) {
    const struct termdiag_snapshot *st;
    termdiag_init();
    st = termdiag_get();
    if (!st || st->cpus == 0U) {
        return -1;
    }
    return 0;
}
