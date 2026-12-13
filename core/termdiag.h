#ifndef CORE_TERMDIAG_H
#define CORE_TERMDIAG_H

#include <stdint.h>

struct termdiag_snapshot {
    uint32_t tasks;
    uint32_t cpus;
    uint64_t ticks;
    uint64_t mem_used;
    uint64_t mem_free;
    uint32_t files;
    uint32_t net_ready;
    uint32_t log_count;
};

void termdiag_init(void);
void termdiag_refresh(void);
uint32_t termdiag_tasks(void);
uint32_t termdiag_cpus(void);
uint64_t termdiag_ticks(void);
uint64_t termdiag_mem_used(void);
uint32_t termdiag_files(void);
uint32_t termdiag_net_ready(void);
const struct termdiag_snapshot *termdiag_get(void);
int termdiag_self_test(void);

#endif
