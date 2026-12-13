#include "job.h"
#include "process.h"
#include "sched.h"

static struct job_record jobs[JOB_CAP];
static uint32_t job_next_id = 1;

static void job_copy_cmd(char *dst, const char *src) {
    uint32_t i = 0;
    if (!dst) {
        return;
    }
    if (!src) {
        dst[0] = '\0';
        return;
    }
    while (src[i] != '\0' && i + 1U < JOB_CMD_LEN) {
        dst[i] = src[i];
        i = i + 1U;
    }
    dst[i] = '\0';
}

void job_init(void) {
    uint32_t i;
    uint32_t c;
    for (i = 0; i < JOB_CAP; i++) {
        jobs[i].id = 0;
        jobs[i].pid = 0;
        jobs[i].tid = 0;
        jobs[i].state = JOB_STATE_EMPTY;
        jobs[i].background = 0;
        jobs[i].notified = 0;
        for (c = 0; c < JOB_CMD_LEN; c++) {
            jobs[i].command[c] = '\0';
        }
    }
    job_next_id = 1;
}

uint32_t job_count(void) {
    uint32_t i;
    uint32_t n = 0;
    for (i = 0; i < JOB_CAP; i++) {
        if (jobs[i].state != JOB_STATE_EMPTY) {
            n = n + 1U;
        }
    }
    return n;
}

const struct job_record *job_get(uint32_t index) {
    if (index >= JOB_CAP) {
        return 0;
    }
    return &jobs[index];
}

const struct job_record *job_find(uint32_t id) {
    uint32_t i;
    for (i = 0; i < JOB_CAP; i++) {
        if (jobs[i].state != JOB_STATE_EMPTY && jobs[i].id == id) {
            return &jobs[i];
        }
    }
    return 0;
}

int job_launch(const char *command, uint32_t background) {
    uint32_t i;
    uint32_t pid = 0;
    int tid;
    for (i = 0; i < JOB_CAP; i++) {
        if (jobs[i].state == JOB_STATE_EMPTY) {
            if (process_create(i + 1U, 1U, &pid) != 0) {
                return -1;
            }
            tid = sched_spawn_bg(0xffffffff80001000ULL, 0x2000ULL, 1U, 4ULL, 0xFFFFFFFFU);
            if (tid < 0) {
                tid = sched_spawn(0xffffffff80001000ULL, 0x2000ULL, 1U, 4ULL, 0xFFFFFFFFU);
            }
            if (tid < 0) {
                (void)process_exit(pid, 1U);
                (void)process_reap(pid);
                return -1;
            }
            if (!background) {
                (void)sched_set_background((uint32_t)tid, 0U);
            }
            if (process_attach_thread(pid, (uint32_t)tid) != 0) {
                (void)sched_exit_slot((uint32_t)tid, 1U);
                (void)sched_reap((uint32_t)tid);
                (void)process_exit(pid, 1U);
                (void)process_reap(pid);
                return -1;
            }
            jobs[i].id = job_next_id;
            job_next_id = job_next_id + 1U;
            jobs[i].pid = pid;
            jobs[i].tid = (uint32_t)tid;
            jobs[i].state = JOB_STATE_RUNNING;
            jobs[i].background = background ? 1U : 0U;
            jobs[i].notified = 0;
            job_copy_cmd(jobs[i].command, command);
            return (int)jobs[i].id;
        }
    }
    return -1;
}

int job_foreground(uint32_t id) {
    uint32_t i;
    for (i = 0; i < JOB_CAP; i++) {
        if (jobs[i].state != JOB_STATE_EMPTY && jobs[i].id == id) {
            jobs[i].background = 0;
            jobs[i].state = JOB_STATE_RUNNING;
            (void)sched_set_background(jobs[i].tid, 0U);
            return 0;
        }
    }
    return -1;
}

int job_background(uint32_t id) {
    uint32_t i;
    for (i = 0; i < JOB_CAP; i++) {
        if (jobs[i].state != JOB_STATE_EMPTY && jobs[i].id == id) {
            jobs[i].background = 1;
            jobs[i].state = JOB_STATE_RUNNING;
            (void)sched_set_background(jobs[i].tid, 1U);
            return 0;
        }
    }
    return -1;
}

int job_notify_exits(void) {
    uint32_t i;
    uint32_t n = 0;
    for (i = 0; i < JOB_CAP; i++) {
        const struct sched_task *task;
        if (jobs[i].state != JOB_STATE_RUNNING) {
            continue;
        }
        task = sched_task(jobs[i].tid);
        if (task && (task->state == SCHED_STATE_DONE || task->state == SCHED_STATE_ZOMBIE)) {
            jobs[i].state = JOB_STATE_DONE;
            jobs[i].notified = 1;
            n = n + 1U;
        }
    }
    return (int)n;
}

int job_self_test(void) {
    int id;
    job_init();
    process_init();
    sched_init();
    id = job_launch("sleep", 1U);
    if (id < 1) {
        return -1;
    }
    if (job_count() == 0U) {
        return -1;
    }
    if (job_foreground((uint32_t)id) != 0 || job_background((uint32_t)id) != 0) {
        return -1;
    }
    (void)job_notify_exits();
    return 0;
}
