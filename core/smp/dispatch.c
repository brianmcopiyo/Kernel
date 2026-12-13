#include "internal.h"

spinlock_t smp_table_lock;
spinlock_t smp_cpu_locks[SMP_MAX_CPUS];
cpu_core_t smp_core_table[SMP_MAX_CPUS];
uint32_t smp_core_count = 0;
uint32_t smp_selected_cpu = 0;
volatile uint32_t smp_executing_cpu_id = 0;
volatile int smp_dispatch_flag = 0;
volatile int smp_dispatch_depth = 0;

volatile uint32_t started_flags[SMP_MAX_CPUS];
volatile uint32_t task_pending[SMP_MAX_CPUS];
volatile uint32_t task_done[SMP_MAX_CPUS];
volatile int task_status[SMP_MAX_CPUS];
char task_command[SMP_MAX_CPUS][SMP_TASK_CMD_CAP];
char cpu_queues[SMP_MAX_CPUS][SMP_QUEUE_CAP][SMP_TASK_CMD_CAP];
uint32_t queue_head[SMP_MAX_CPUS];
uint32_t queue_tail[SMP_MAX_CPUS];
uint32_t queue_depth[SMP_MAX_CPUS];
volatile uint32_t task_cancel[SMP_MAX_CPUS];
volatile uint32_t task_generation[SMP_MAX_CPUS];
volatile uint32_t task_running_generation[SMP_MAX_CPUS];
volatile uint32_t task_busy[SMP_MAX_CPUS];
volatile uint32_t task_queued_generation[SMP_MAX_CPUS];
volatile uint32_t exec_stack[8];
volatile uint32_t exec_stack_depth = 0;
int smp_ready = 0;
char task_output[SMP_MAX_CPUS][SMP_TASK_OUT_CAP];
volatile uint32_t task_output_len[SMP_MAX_CPUS];
volatile int task_output_idx = -1;
