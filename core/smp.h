#ifndef CORE_SMP_H
#define CORE_SMP_H

#include <stddef.h>
#include <stdint.h>

#define SMP_MAX_CPUS 64

typedef enum {
    CPU_STATE_OFFLINE = 0,
    CPU_STATE_IDLE = 1,
    CPU_STATE_RUNNING = 2,
    CPU_STATE_HALTED = 3
} cpu_state_t;

typedef struct {
    uint32_t cpu_id;
    uint32_t lapic_id;
    int is_bsp;
    cpu_state_t state;
    uint64_t ticks;
    uint64_t tasks_dispatched;
} cpu_core_t;

void smp_init(void);
uint32_t smp_cpu_count(void);
uint32_t smp_current_cpu(void);
int smp_select_cpu(uint32_t cpu_id);
uint32_t smp_least_loaded_cpu(void);
uint32_t smp_select_target_cpu(void);
void smp_record_dispatch(uint32_t cpu_id);
const cpu_core_t *smp_get_core(uint32_t idx);
int smp_execute_command(const char *line);

#endif
