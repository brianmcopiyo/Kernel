#ifndef CORE_PROCESS_H
#define CORE_PROCESS_H

#include <stdint.h>

#define PROCESS_CAP 16U
#define PROCESS_THREAD_CAP 8U

#define PROCESS_STATE_UNUSED 0U
#define PROCESS_STATE_LIVE 1U
#define PROCESS_STATE_ZOMBIE 2U

struct process_record {
    uint32_t pid;
    uint32_t parent;
    uint32_t app_id;
    uint32_t state;
    uint32_t exit_code;
    uint32_t generation;
    uint32_t thread_count;
    uint32_t threads[PROCESS_THREAD_CAP];
    uint32_t waiter;
};

void process_init(void);
uint32_t process_count(void);
const struct process_record *process_get(uint32_t index);
const struct process_record *process_find(uint32_t pid);
int process_create(uint32_t app_id, uint32_t parent, uint32_t *out_pid);
int process_attach_thread(uint32_t pid, uint32_t tid);
int process_exit(uint32_t pid, uint32_t code);
int process_wait(uint32_t pid, uint32_t *code);
int process_reap(uint32_t pid);
int process_self_test(void);

#endif
