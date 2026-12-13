#include "process.h"
#include "sched.h"
#include "syncprim.h"
#include "ipc.h"

static struct process_record processes[PROCESS_CAP];
static uint32_t process_next_pid = 1;
static uint32_t process_used = 0;

void process_init(void) {
    uint32_t i;
    uint32_t t;
    for (i = 0; i < PROCESS_CAP; i++) {
        processes[i].pid = 0;
        processes[i].parent = 0;
        processes[i].app_id = 0;
        processes[i].state = PROCESS_STATE_UNUSED;
        processes[i].exit_code = 0;
        processes[i].generation = 0;
        processes[i].thread_count = 0;
        processes[i].waiter = 0xFFFFFFFFU;
        for (t = 0; t < PROCESS_THREAD_CAP; t++) {
            processes[i].threads[t] = 0xFFFFFFFFU;
        }
    }
    processes[0].pid = 1;
    processes[0].parent = 0;
    processes[0].app_id = 0;
    processes[0].state = PROCESS_STATE_LIVE;
    processes[0].generation = 1;
    processes[0].thread_count = 1;
    processes[0].threads[0] = 0;
    process_next_pid = 2;
    process_used = 1;
}

uint32_t process_count(void) {
    return process_used;
}

const struct process_record *process_get(uint32_t index) {
    if (index >= PROCESS_CAP) {
        return 0;
    }
    return &processes[index];
}

const struct process_record *process_find(uint32_t pid) {
    uint32_t i;
    for (i = 0; i < PROCESS_CAP; i++) {
        if (processes[i].state != PROCESS_STATE_UNUSED && processes[i].pid == pid) {
            return &processes[i];
        }
    }
    return 0;
}

int process_create(uint32_t app_id, uint32_t parent, uint32_t *out_pid) {
    uint32_t i;
    for (i = 0; i < PROCESS_CAP; i++) {
        if (processes[i].state == PROCESS_STATE_UNUSED) {
            uint32_t t;
            processes[i].generation = processes[i].generation + 1U;
            processes[i].pid = process_next_pid;
            process_next_pid = process_next_pid + 1U;
            if (process_next_pid == 0U) {
                process_next_pid = 1U;
            }
            processes[i].parent = parent;
            processes[i].app_id = app_id;
            processes[i].state = PROCESS_STATE_LIVE;
            processes[i].exit_code = 0;
            processes[i].thread_count = 0;
            processes[i].waiter = 0xFFFFFFFFU;
            for (t = 0; t < PROCESS_THREAD_CAP; t++) {
                processes[i].threads[t] = 0xFFFFFFFFU;
            }
            process_used = process_used + 1U;
            if (out_pid) {
                *out_pid = processes[i].pid;
            }
            return 0;
        }
    }
    return -1;
}

int process_attach_thread(uint32_t pid, uint32_t tid) {
    uint32_t i;
    uint32_t t;
    for (i = 0; i < PROCESS_CAP; i++) {
        if (processes[i].state == PROCESS_STATE_LIVE && processes[i].pid == pid) {
            if (processes[i].thread_count >= PROCESS_THREAD_CAP) {
                return -1;
            }
            t = processes[i].thread_count;
            processes[i].threads[t] = tid;
            processes[i].thread_count = t + 1U;
            return 0;
        }
    }
    return -1;
}

int process_exit(uint32_t pid, uint32_t code) {
    uint32_t i;
    uint32_t t;
    for (i = 0; i < PROCESS_CAP; i++) {
        if (processes[i].state == PROCESS_STATE_LIVE && processes[i].pid == pid) {
            for (t = 0; t < processes[i].thread_count; t++) {
                uint32_t tid = processes[i].threads[t];
                if (tid >= SCHED_TASK_COUNT) {
                    continue;
                }
                (void)sync_mutex_release_owner(tid);
                (void)ipc_drop_sender(tid);
                if (tid != sched_current()) {
                    (void)sched_exit_slot(tid, code);
                }
            }
            processes[i].exit_code = code;
            processes[i].state = PROCESS_STATE_ZOMBIE;
            if (processes[i].waiter != 0xFFFFFFFFU) {
                (void)sched_unblock(processes[i].waiter);
                processes[i].waiter = 0xFFFFFFFFU;
            }
            return 0;
        }
    }
    return -1;
}

int process_wait(uint32_t pid, uint32_t *code) {
    uint32_t i;
    for (i = 0; i < PROCESS_CAP; i++) {
        if (processes[i].state == PROCESS_STATE_ZOMBIE && processes[i].pid == pid) {
            if (code) {
                *code = processes[i].exit_code;
            }
            return 0;
        }
        if (processes[i].state == PROCESS_STATE_LIVE && processes[i].pid == pid) {
            processes[i].waiter = sched_current();
            return sched_block();
        }
    }
    return -1;
}

int process_reap(uint32_t pid) {
    uint32_t i;
    uint32_t t;
    for (i = 0; i < PROCESS_CAP; i++) {
        if (processes[i].state == PROCESS_STATE_ZOMBIE && processes[i].pid == pid) {
            for (t = 0; t < processes[i].thread_count; t++) {
                (void)sched_reap(processes[i].threads[t]);
                processes[i].threads[t] = 0xFFFFFFFFU;
            }
            processes[i].state = PROCESS_STATE_UNUSED;
            processes[i].pid = 0;
            processes[i].thread_count = 0;
            processes[i].generation = processes[i].generation + 1U;
            if (process_used > 0U) {
                process_used = process_used - 1U;
            }
            return 0;
        }
    }
    return -1;
}

int process_self_test(void) {
    uint32_t pid = 0;
    uint32_t code = 0xFFFFFFFFU;
    process_init();
    if (process_create(2U, 1U, &pid) != 0 || pid == 0U) {
        return -1;
    }
    if (!process_find(pid)) {
        return -1;
    }
    if (process_exit(pid, 13U) != 0) {
        return -1;
    }
    if (process_wait(pid, &code) != 0 || code != 13U) {
        return -1;
    }
    if (process_reap(pid) != 0) {
        return -1;
    }
    if (process_find(pid)) {
        return -1;
    }
    return 0;
}
