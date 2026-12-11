#ifndef CORE_SMP_H
#define CORE_SMP_H

#include <stddef.h>
#include <stdint.h>

#define SMP_MAX_CPUS 128
#define SMP_TASK_CMD_CAP 128
#define SMP_QUEUE_CAP 16

typedef struct {
    volatile uint32_t locked;
    volatile uint32_t owner;
    volatile uint32_t depth;
} spinlock_t;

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
    uint64_t preemptions;
    uint64_t tasks_dispatched;
    uint64_t tasks_completed;
    int last_status;
    int exec_status;
    uint32_t queue_depth;
    char last_cmd[SMP_TASK_CMD_CAP];
    char queue[SMP_QUEUE_CAP][SMP_TASK_CMD_CAP];
} cpu_core_t;

void spinlock_init(spinlock_t *lock);
void spinlock_acquire(spinlock_t *lock);
void spinlock_release(spinlock_t *lock);
void smp_init(void);
uint32_t smp_cpu_count(void);
uint32_t smp_current_cpu(void);
int smp_select_cpu(uint32_t cpu_id);
uint32_t smp_least_loaded_cpu(void);
uint32_t smp_select_target_cpu(int prefer_ap);
void smp_record_dispatch(uint32_t cpu_id);
void smp_note_command(uint32_t cpu_id, const char *cmd);
int smp_dispatch_task(uint32_t target_cpu, const char *cmd);
int smp_dispatch_active(void);
uint32_t smp_executing_cpu(void);
const cpu_core_t *smp_get_core(uint32_t idx);
int smp_execute_command(const char *line);

#endif
