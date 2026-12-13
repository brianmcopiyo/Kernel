#ifndef CORE_JOB_H
#define CORE_JOB_H

#include <stdint.h>

#define JOB_CAP 8U
#define JOB_CMD_LEN 64U

#define JOB_STATE_EMPTY 0U
#define JOB_STATE_RUNNING 1U
#define JOB_STATE_STOPPED 2U
#define JOB_STATE_DONE 3U

struct job_record {
    uint32_t id;
    uint32_t pid;
    uint32_t tid;
    uint32_t state;
    uint32_t background;
    uint32_t notified;
    char command[JOB_CMD_LEN];
};

void job_init(void);
uint32_t job_count(void);
const struct job_record *job_get(uint32_t index);
const struct job_record *job_find(uint32_t id);
int job_launch(const char *command, uint32_t background);
int job_foreground(uint32_t id);
int job_background(uint32_t id);
int job_notify_exits(void);
int job_self_test(void);

#endif
