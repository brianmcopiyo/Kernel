#ifndef CORE_SMP_INTERNAL_H
#define CORE_SMP_INTERNAL_H

#include "dispatch.h"
#include "../../drivers/console/console.h"
#include "lock.h"
#include "../shell.h"
#include "../../boot/requests.h"
#include "../../mm/pmm.h"
#include "../../mm/vmm.h"

#define SMP_STACK_PAGES 16U
#define SMP_START_SPINS 2000000U
#define SMP_TASK_SPINS 400000000U
#define SMP_TASK_OUT_CAP 512U

extern volatile uint32_t started_flags[SMP_MAX_CPUS];
extern volatile uint32_t task_pending[SMP_MAX_CPUS];
extern volatile uint32_t task_done[SMP_MAX_CPUS];
extern volatile int task_status[SMP_MAX_CPUS];
extern char task_command[SMP_MAX_CPUS][SMP_TASK_CMD_CAP];
extern char cpu_queues[SMP_MAX_CPUS][SMP_QUEUE_CAP][SMP_TASK_CMD_CAP];
extern uint32_t queue_head[SMP_MAX_CPUS];
extern uint32_t queue_tail[SMP_MAX_CPUS];
extern uint32_t queue_depth[SMP_MAX_CPUS];
extern volatile uint32_t task_cancel[SMP_MAX_CPUS];
extern volatile uint32_t task_generation[SMP_MAX_CPUS];
extern volatile uint32_t task_running_generation[SMP_MAX_CPUS];
extern volatile uint32_t task_busy[SMP_MAX_CPUS];
extern volatile uint32_t task_queued_generation[SMP_MAX_CPUS];
extern volatile uint32_t exec_stack[8];
extern volatile uint32_t exec_stack_depth;
extern int smp_ready;
extern char task_output[SMP_MAX_CPUS][SMP_TASK_OUT_CAP];
extern volatile uint32_t task_output_len[SMP_MAX_CPUS];
extern volatile int task_output_idx;

void ap_console_sink(char c);
void flush_task_output(int idx);
void set_executing_cpu(uint32_t cpu_id);
void set_dispatch_flag(int active);
void push_executing_cpu(uint32_t next_cpu);
void pop_executing_cpu(void);
int queue_push_locked(int idx, const char *cmd);
void queue_pop_locked(int idx);
void queue_drain_locked(int idx);
void queue_finish_locked(int idx, uint32_t generation);
int find_core_by_lapic(uint32_t lapic_id);
void register_core(uint32_t cpu_id, uint32_t lapic_id, int is_bsp, cpu_state_t state);
void start_application_processor(uint32_t idx, struct limine_mp_info *info);

#endif
