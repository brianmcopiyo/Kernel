#include "pool.h"
#include "../../mm/pmm.h"
#include "../../mm/vmm.h"

spinlock_t mem_lock;
mem_pool_t pool_table[MEM_MAX_POOLS];
mem_region_t region_table[MEM_MAX_REGIONS];
uint32_t region_count = 0;
uint64_t pool_cursor[MEM_MAX_POOLS];
uint64_t pool_limit[MEM_MAX_POOLS];
mem_alloc_record_t alloc_table[MEM_MAX_ALLOCS];
uint32_t alloc_sequence = 0;
int memory_ready = 0;
uint64_t held_runs[2048];

void mem_refresh_pool_free(uint32_t idx) {
    if (idx >= MEM_MAX_POOLS) {
        return;
    }
    if (pool_table[idx].used_bytes > pool_table[idx].total_bytes) {
        pool_table[idx].used_bytes = pool_table[idx].total_bytes;
    }
    pool_table[idx].free_bytes = pool_table[idx].total_bytes - pool_table[idx].used_bytes;
    pool_table[idx].allocated_bytes = pool_table[idx].used_bytes;
}

int mem_find_free_record(void) {
    uint32_t i;
    for (i = 0; i < MEM_MAX_ALLOCS; i++) {
        if (!alloc_table[i].active && !alloc_table[i].cached) {
            return (int)i;
        }
    }
    return -1;
}

uint32_t mem_count_cached(mem_pool_id_t pool) {
    uint32_t i;
    uint32_t n = 0;
    for (i = 0; i < MEM_MAX_ALLOCS; i++) {
        if (alloc_table[i].cached && alloc_table[i].pool == pool) {
            n++;
        }
    }
    return n;
}

uint64_t mem_cached_bytes(mem_pool_id_t pool) {
    uint32_t i;
    uint64_t n = 0;
    for (i = 0; i < MEM_MAX_ALLOCS; i++) {
        if (alloc_table[i].cached && alloc_table[i].pool == pool) {
            uint64_t add;
            if (alloc_table[i].pages > (~0ULL / PMM_PAGE_SIZE)) {
                continue;
            }
            add = alloc_table[i].pages * PMM_PAGE_SIZE;
            if (n > (~0ULL - add)) {
                return ~0ULL;
            }
            n += add;
        }
    }
    return n;
}

static uint64_t align_request(uint64_t bytes) {
    if (bytes == 0 || bytes > (~0ULL - 15ULL)) {
        return 0;
    }
    return (bytes + 15ULL) & ~15ULL;
}

static void write_guard(uint64_t phys, uint64_t pages) {
    uint32_t *guard;
    if (pages == 0) {
        return;
    }
    guard = (uint32_t *)vmm_phys_to_virt(phys + (pages - 1ULL) * PMM_PAGE_SIZE);
    if (guard != 0) {
        *guard = MEM_GUARD_MAGIC;
    }
}

static int check_guard(const mem_alloc_record_t *record) {
    uint32_t *guard;
    if (record == 0 || record->pages == 0 || record->address == 0) {
        return -1;
    }
    guard = (uint32_t *)vmm_phys_to_virt(record->address + (record->pages - 1ULL) * PMM_PAGE_SIZE);
    if (guard == 0 || *guard != MEM_GUARD_MAGIC) {
        return -1;
    }
    return 0;
}

static int allocate_pool_pages(mem_pool_id_t pool, uint64_t pages, uint64_t *out_phys) {
    uint32_t held_count = 0;
    uint32_t attempt;
    int found = 0;
    if (out_phys == 0 || pages == 0) {
        return -1;
    }
    for (attempt = 0; attempt < 2048U; attempt++) {
        void *phys_ptr = pages == 1 ? pmm_alloc_page() : pmm_alloc_pages((size_t)pages);
        uint64_t phys;
        if (phys_ptr == 0) {
            break;
        }
        phys = (uint64_t)(uintptr_t)phys_ptr;
        if (mem_pool_range_ok(pool, phys, pages)) {
            *out_phys = phys;
            found = 1;
            break;
        }
        if (held_count >= 2048U) {
            pmm_free_pages((void *)(uintptr_t)phys, (size_t)pages);
            break;
        }
        held_runs[held_count++] = phys;
    }
    for (attempt = 0; attempt < held_count; attempt++) {
        pmm_free_pages((void *)(uintptr_t)held_runs[attempt], (size_t)pages);
    }
    return found ? 0 : -1;
}

static void restore_cached_extent(mem_pool_id_t pool, uint64_t address, uint64_t pages) {
    int slot = mem_find_free_record();
    if (slot < 0 || address == 0 || pages == 0) {
        return;
    }
    alloc_table[slot].pool = pool;
    alloc_table[slot].address = address;
    alloc_table[slot].offset = address;
    alloc_table[slot].pages = pages;
    alloc_table[slot].charged = pages * PMM_PAGE_SIZE;
    alloc_table[slot].bytes = 0;
    alloc_table[slot].cached = 1;
    alloc_table[slot].active = 0;
}

static int take_cached_extent(mem_pool_id_t pool, uint64_t pages, uint64_t *out_phys) {
    int best = -1;
    uint32_t i;
    for (i = 0; i < MEM_MAX_ALLOCS; i++) {
        if (alloc_table[i].cached && alloc_table[i].pool == pool && alloc_table[i].pages >= pages &&
            mem_pool_range_ok(pool, alloc_table[i].address, pages)) {
            if (best < 0 || alloc_table[i].pages < alloc_table[best].pages) {
                best = (int)i;
            }
        }
    }
    if (best < 0) {
        return -1;
    }
    *out_phys = alloc_table[best].address;
    if (alloc_table[best].pages > pages) {
        int slot = mem_find_free_record();
        if (slot >= 0) {
            alloc_table[slot].pool = pool;
            alloc_table[slot].address = alloc_table[best].address + pages * PMM_PAGE_SIZE;
            alloc_table[slot].offset = alloc_table[slot].address;
            alloc_table[slot].pages = alloc_table[best].pages - pages;
            alloc_table[slot].charged = alloc_table[slot].pages * PMM_PAGE_SIZE;
            alloc_table[slot].bytes = 0;
            alloc_table[slot].cached = 1;
            alloc_table[slot].active = 0;
        } else {
            return -1;
        }
    }
    alloc_table[best].cached = 0;
    alloc_table[best].active = 0;
    alloc_table[best].pages = 0;
    alloc_table[best].address = 0;
    return 0;
}

static void coalesce_cached(mem_pool_id_t pool) {
    int changed = 1;
    while (changed) {
        uint32_t i;
        uint32_t j;
        changed = 0;
        for (i = 0; i < MEM_MAX_ALLOCS; i++) {
            if (!alloc_table[i].cached || alloc_table[i].pool != pool) {
                continue;
            }
            for (j = 0; j < MEM_MAX_ALLOCS; j++) {
                uint64_t end;
                if (i == j || !alloc_table[j].cached || alloc_table[j].pool != pool) {
                    continue;
                }
                end = alloc_table[i].address + alloc_table[i].pages * PMM_PAGE_SIZE;
                if (end == alloc_table[j].address) {
                    alloc_table[i].pages += alloc_table[j].pages;
                    alloc_table[i].charged = alloc_table[i].pages * PMM_PAGE_SIZE;
                    alloc_table[j].cached = 0;
                    alloc_table[j].pages = 0;
                    alloc_table[j].address = 0;
                    alloc_table[j].charged = 0;
                    changed = 1;
                }
            }
        }
    }
}

static void clear_extent(uint64_t phys, uint64_t bytes) {
    uint8_t *dst = (uint8_t *)vmm_phys_to_virt(phys);
    uint64_t i;
    if (dst == 0) {
        return;
    }
    for (i = 0; i < bytes; i++) {
        dst[i] = 0;
    }
}

void mem_pool_setup_locked(void) {
    uint64_t i;
    pool_table[0].id = MEM_POOL_DMA;
    pool_table[0].name = "dma";
    pool_table[1].id = MEM_POOL_NORMAL;
    pool_table[1].name = "normal";
    pool_table[2].id = MEM_POOL_HIGH;
    pool_table[2].name = "high";
    pool_table[3].id = MEM_POOL_DEVICE;
    pool_table[3].name = "device";
    for (i = 0; i < MEM_MAX_POOLS; i++) {
        pool_table[i].base_addr = 0;
        pool_table[i].limit_addr = 0;
        pool_table[i].total_bytes = 0;
        pool_table[i].used_bytes = 0;
        pool_table[i].free_bytes = 0;
        pool_table[i].allocated_bytes = 0;
        pool_table[i].cached_bytes = 0;
        pool_table[i].alloc_count = 0;
        pool_cursor[i] = 0;
        pool_limit[i] = 0;
    }
    for (i = 0; i < MEM_MAX_ALLOCS; i++) {
        alloc_table[i].active = 0;
        alloc_table[i].offset = 0;
        alloc_table[i].bytes = 0;
        alloc_table[i].charged = 0;
        alloc_table[i].pages = 0;
        alloc_table[i].address = 0;
        alloc_table[i].virt_addr = 0;
        alloc_table[i].dma_addr = 0;
        alloc_table[i].frame = 0;
        alloc_table[i].sequence = 0;
        alloc_table[i].guard = 0;
        alloc_table[i].cached = 0;
    }
    alloc_sequence = 0;
}

uint64_t mem_pool_allocate(mem_pool_id_t pool, uint64_t bytes) {
    uint32_t idx;
    uint64_t aligned;
    uint64_t pages;
    uint64_t charged;
    int slot;
    void *phys_ptr;
    uint64_t phys = 0;
    int reused = 0;
    spinlock_acquire(&mem_lock);
    if ((uint32_t)pool >= MEM_MAX_POOLS || bytes == 0) {
        spinlock_release(&mem_lock);
        return 0;
    }
    idx = (uint32_t)pool;
    if (pool_table[idx].total_bytes == 0) {
        spinlock_release(&mem_lock);
        return 0;
    }
    aligned = align_request(bytes);
    if (aligned == 0) {
        spinlock_release(&mem_lock);
        return 0;
    }
    pages = (aligned + (PMM_PAGE_SIZE - 1ULL)) / PMM_PAGE_SIZE;
    if (pages == 0 || pages > (~0ULL / PMM_PAGE_SIZE) - 1ULL) {
        spinlock_release(&mem_lock);
        return 0;
    }
    pages += 1ULL;
    charged = pages * PMM_PAGE_SIZE;
    if (charged < bytes || charged > pool_table[idx].free_bytes || charged > pool_table[idx].total_bytes) {
        spinlock_release(&mem_lock);
        return 0;
    }
    slot = mem_find_free_record();
    if (slot < 0) {
        spinlock_release(&mem_lock);
        return 0;
    }
    if (take_cached_extent(pool, pages, &phys) == 0 && phys != 0) {
        reused = 1;
    }
    if (!reused) {
        if (allocate_pool_pages(pool, pages, &phys) != 0 || phys == 0) {
            spinlock_release(&mem_lock);
            return 0;
        }
        phys_ptr = (void *)(uintptr_t)phys;
        (void)phys_ptr;
    }
    if (!mem_extent_bounds_ok(pool, phys, pages)) {
        if (reused) {
            restore_cached_extent(pool, phys, pages);
        } else {
            pmm_free_pages((void *)(uintptr_t)phys, (size_t)pages);
        }
        spinlock_release(&mem_lock);
        return 0;
    }
    {
        uint64_t virt_addr = 0;
        uint64_t dma_addr = 0;
        if (mem_bind_frame_mapping(phys, pages, &virt_addr, &dma_addr) != 0) {
            if (reused) {
                restore_cached_extent(pool, phys, pages);
            } else {
                pmm_free_pages((void *)(uintptr_t)phys, (size_t)pages);
            }
            spinlock_release(&mem_lock);
            return 0;
        }
        if (pool == MEM_POOL_DMA && (dma_addr >= MEM_DMA_LIMIT || dma_addr != phys)) {
            if (reused) {
                restore_cached_extent(pool, phys, pages);
            } else {
                pmm_free_pages((void *)(uintptr_t)phys, (size_t)pages);
            }
            spinlock_release(&mem_lock);
            return 0;
        }
        if (dma_addr != phys || virt_addr == 0) {
            if (reused) {
                restore_cached_extent(pool, phys, pages);
            } else {
                pmm_free_pages((void *)(uintptr_t)phys, (size_t)pages);
            }
            spinlock_release(&mem_lock);
            return 0;
        }
        alloc_table[slot].virt_addr = virt_addr;
        alloc_table[slot].dma_addr = dma_addr;
        alloc_table[slot].frame = phys;
    }
    clear_extent(phys, charged);
    write_guard(phys, pages);
    alloc_table[slot].pool = pool;
    alloc_table[slot].offset = phys;
    alloc_table[slot].bytes = bytes;
    alloc_table[slot].charged = charged;
    alloc_table[slot].pages = pages;
    alloc_table[slot].address = phys;
    alloc_table[slot].sequence = ++alloc_sequence;
    alloc_table[slot].guard = MEM_GUARD_MAGIC;
    alloc_table[slot].active = 1;
    alloc_table[slot].cached = 0;
    pool_table[idx].used_bytes += charged;
    pool_table[idx].alloc_count++;
    pool_cursor[idx] = phys;
    mem_refresh_pool_free(idx);
    spinlock_release(&mem_lock);
    return phys;
}

int mem_pool_release(mem_pool_id_t pool, uint64_t bytes) {
    uint32_t idx;
    int found = -1;
    uint32_t i;
    mem_alloc_record_t *record;
    spinlock_acquire(&mem_lock);
    if ((uint32_t)pool >= MEM_MAX_POOLS || bytes == 0) {
        spinlock_release(&mem_lock);
        return -1;
    }
    idx = (uint32_t)pool;
    for (i = 0; i < MEM_MAX_ALLOCS; i++) {
        if (alloc_table[i].active && alloc_table[i].pool == pool && alloc_table[i].bytes == bytes) {
            if (found < 0 || alloc_table[i].sequence > alloc_table[found].sequence) {
                found = (int)i;
            }
        }
    }
    if (found < 0) {
        spinlock_release(&mem_lock);
        return -1;
    }
    record = &alloc_table[found];
    if (bytes > pool_table[idx].total_bytes || record->charged > pool_table[idx].used_bytes ||
        !mem_extent_bounds_ok(pool, record->address, record->pages) ||
        record->charged != record->pages * PMM_PAGE_SIZE || check_guard(record) != 0 ||
        record->guard != MEM_GUARD_MAGIC ||
        record->frame != record->address || record->dma_addr != record->address ||
        (record->address & 15ULL) != 0 ||
        !mem_pool_range_ok(pool, record->address, record->pages) ||
        record->virt_addr == 0 ||
        vmm_virt_to_phys((const void *)(uintptr_t)record->virt_addr) != record->address) {
        spinlock_release(&mem_lock);
        return -1;
    }
    if (pool == MEM_POOL_DMA && record->dma_addr + record->charged > MEM_DMA_LIMIT) {
        spinlock_release(&mem_lock);
        return -1;
    }
    pool_table[idx].used_bytes -= record->charged;
    if (pool_table[idx].alloc_count > 0) {
        pool_table[idx].alloc_count--;
    }
    record->active = 0;
    record->cached = 1;
    record->bytes = 0;
    record->guard = 0;
    coalesce_cached(pool);
    pool_table[idx].cached_bytes = mem_cached_bytes(pool);
    mem_refresh_pool_free(idx);
    spinlock_release(&mem_lock);
    return 0;
}
