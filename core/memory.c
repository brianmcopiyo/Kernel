#include "memory.h"
#include "memory/pool.h"

void mem_init(void) {
    uint64_t i;
    if (memory_ready) {
        return;
    }
    spinlock_init(&mem_lock);
    spinlock_acquire(&mem_lock);
    mem_pool_setup_locked();
    mem_map_register_locked();
    for (i = 0; i < MEM_MAX_POOLS; i++) {
        mem_refresh_pool_free((uint32_t)i);
    }
    memory_ready = 1;
    spinlock_release(&mem_lock);
}

uint32_t mem_pool_count(void) {
    return MEM_MAX_POOLS;
}

uint32_t mem_region_count(void) {
    return mem_map_region_count();
}

const mem_pool_t *mem_get_pool(uint32_t idx) {
    return mem_map_get_pool(idx);
}

const mem_region_t *mem_get_region(uint32_t idx) {
    return mem_map_get_region(idx);
}

int mem_pool_info(mem_pool_id_t pool, mem_pool_t *out) {
    return mem_map_pool_info(pool, out);
}

uint64_t mem_pool_alloc(mem_pool_id_t pool, uint64_t bytes) {
    return mem_pool_allocate(pool, bytes);
}

int mem_pool_free(mem_pool_id_t pool, uint64_t bytes) {
    return mem_pool_release(pool, bytes);
}

int mem_execute_command(const char *line) {
    return mem_command_execute(line);
}
