#ifndef CORE_MEMORY_H
#define CORE_MEMORY_H

#include <stddef.h>
#include <stdint.h>

#define MEM_MAX_POOLS 4
#define MEM_MAX_REGIONS 96
#define MEM_MAX_ALLOCS 256
#define MEM_PAGE_SIZE 4096ULL
#define MEM_GUARD_MAGIC 0x4D454D47U

typedef enum {
    MEM_POOL_DMA = 0,
    MEM_POOL_NORMAL = 1,
    MEM_POOL_HIGH = 2,
    MEM_POOL_DEVICE = 3
} mem_pool_id_t;

typedef struct {
    mem_pool_id_t id;
    const char *name;
    uint64_t base_addr;
    uint64_t limit_addr;
    uint64_t total_bytes;
    uint64_t used_bytes;
    uint64_t free_bytes;
    uint64_t allocated_bytes;
    uint64_t cached_bytes;
    uint64_t alloc_count;
} mem_pool_t;

typedef struct {
    uint64_t base;
    uint64_t virt_base;
    uint64_t length;
    mem_pool_id_t pool;
    const char *kind;
} mem_region_t;

typedef struct {
    mem_pool_id_t pool;
    uint64_t offset;
    uint64_t bytes;
    uint64_t charged;
    uint64_t pages;
    uint64_t address;
    uint64_t virt_addr;
    uint64_t dma_addr;
    uint64_t frame;
    uint32_t sequence;
    uint32_t guard;
    int active;
    int cached;
} mem_alloc_record_t;

void mem_init(void);
uint32_t mem_pool_count(void);
uint32_t mem_region_count(void);
const mem_pool_t *mem_get_pool(uint32_t idx);
const mem_region_t *mem_get_region(uint32_t idx);
int mem_pool_info(mem_pool_id_t pool, mem_pool_t *out);
uint64_t mem_pool_alloc(mem_pool_id_t pool, uint64_t bytes);
int mem_pool_free(mem_pool_id_t pool, uint64_t bytes);
int mem_execute_command(const char *line);

#endif
