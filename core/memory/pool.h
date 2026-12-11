#ifndef CORE_MEMORY_POOL_H
#define CORE_MEMORY_POOL_H

#include "../memory.h"
#include "../smp.h"

#define MEM_DMA_LIMIT 0x1000000ULL
#define MEM_HIGH_LIMIT 0x100000000ULL

extern spinlock_t mem_lock;
extern mem_pool_t pool_table[MEM_MAX_POOLS];
extern mem_region_t region_table[MEM_MAX_REGIONS];
extern uint32_t region_count;
extern uint64_t pool_cursor[MEM_MAX_POOLS];
extern uint64_t pool_limit[MEM_MAX_POOLS];
extern mem_alloc_record_t alloc_table[MEM_MAX_ALLOCS];
extern uint32_t alloc_sequence;
extern int memory_ready;
extern uint64_t held_runs[2048];

void mem_refresh_pool_free(uint32_t idx);
int mem_find_free_record(void);
uint32_t mem_count_cached(mem_pool_id_t pool);
uint64_t mem_cached_bytes(mem_pool_id_t pool);
void mem_pool_setup_locked(void);
void mem_map_register_locked(void);
int mem_extent_bounds_ok(mem_pool_id_t pool, uint64_t address, uint64_t pages);
int mem_pool_range_ok(mem_pool_id_t pool, uint64_t address, uint64_t pages);
int mem_bind_frame_mapping(uint64_t phys, uint64_t pages, uint64_t *virt_out, uint64_t *dma_out);
uint64_t mem_pool_allocate(mem_pool_id_t pool, uint64_t bytes);
int mem_pool_release(mem_pool_id_t pool, uint64_t bytes);
uint32_t mem_map_region_count(void);
const mem_pool_t *mem_map_get_pool(uint32_t idx);
const mem_region_t *mem_map_get_region(uint32_t idx);
int mem_map_pool_info(mem_pool_id_t pool, mem_pool_t *out);
int mem_command_execute(const char *line);

#endif
