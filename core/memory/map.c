#include "pool.h"
#include "../../boot/requests.h"
#include "../../mm/vmm.h"

static const char *kind_name(uint64_t type) {
    if (type == LIMINE_MEMMAP_USABLE) {
        return "usable";
    }
    if (type == LIMINE_MEMMAP_RESERVED) {
        return "reserved";
    }
    if (type == LIMINE_MEMMAP_ACPI_RECLAIMABLE) {
        return "reclaimable";
    }
    if (type == LIMINE_MEMMAP_ACPI_NVS) {
        return "nvs";
    }
    if (type == LIMINE_MEMMAP_BAD_MEMORY) {
        return "bad";
    }
    if (type == LIMINE_MEMMAP_BOOTLOADER_RECLAIMABLE) {
        return "reclaimable";
    }
    if (type == LIMINE_MEMMAP_EXECUTABLE_AND_MODULES) {
        return "kernel";
    }
    if (type == LIMINE_MEMMAP_FRAMEBUFFER) {
        return "framebuffer";
    }
    if (type == LIMINE_MEMMAP_RESERVED_MAPPED) {
        return "reserved";
    }
    return "reserved";
}

static mem_pool_id_t classify_pool(uint64_t base, uint64_t type) {
    if (type == LIMINE_MEMMAP_FRAMEBUFFER || type == LIMINE_MEMMAP_RESERVED_MAPPED) {
        return MEM_POOL_DEVICE;
    }
    if (base < MEM_DMA_LIMIT) {
        return MEM_POOL_DMA;
    }
    if (base >= MEM_HIGH_LIMIT) {
        return MEM_POOL_HIGH;
    }
    return MEM_POOL_NORMAL;
}

static void add_region(uint64_t base, uint64_t length, mem_pool_id_t pool, const char *kind) {
    mem_region_t *region;
    if (region_count >= MEM_MAX_REGIONS || length == 0) {
        return;
    }
    region = &region_table[region_count++];
    region->base = base;
    region->virt_base = base + vmm_get_hhdm_offset();
    region->length = length;
    region->pool = pool;
    region->kind = kind;
}

static void account_usable(mem_pool_id_t pool, uint64_t base, uint64_t length);

static void account_usable_span(uint64_t base, uint64_t length) {
    uint64_t end;
    if (length == 0 || base > (~0ULL - length)) {
        return;
    }
    end = base + length;
    if (base < MEM_DMA_LIMIT) {
        uint64_t dma_end = end < MEM_DMA_LIMIT ? end : MEM_DMA_LIMIT;
        if (dma_end > base) {
            account_usable(MEM_POOL_DMA, base, dma_end - base);
        }
    }
    {
        uint64_t normal_start = base > MEM_DMA_LIMIT ? base : MEM_DMA_LIMIT;
        uint64_t normal_end = end < MEM_HIGH_LIMIT ? end : MEM_HIGH_LIMIT;
        if (normal_start < MEM_HIGH_LIMIT && normal_end > normal_start) {
            account_usable(MEM_POOL_NORMAL, normal_start, normal_end - normal_start);
        }
    }
    if (end > MEM_HIGH_LIMIT) {
        uint64_t high_start = base > MEM_HIGH_LIMIT ? base : MEM_HIGH_LIMIT;
        if (end > high_start) {
            account_usable(MEM_POOL_HIGH, high_start, end - high_start);
        }
    }
}

static void account_usable(mem_pool_id_t pool, uint64_t base, uint64_t length) {
    uint32_t idx = (uint32_t)pool;
    uint64_t end;
    if (length == 0 || base > (~0ULL - length)) {
        return;
    }
    end = base + length;
    pool_table[idx].total_bytes += length;
    if (pool_limit[idx] == 0 || base < pool_cursor[idx]) {
        pool_cursor[idx] = base;
    }
    if (end > pool_limit[idx]) {
        pool_limit[idx] = end;
    }
    pool_table[idx].base_addr = pool_cursor[idx];
    pool_table[idx].limit_addr = pool_limit[idx];
}

int mem_extent_bounds_ok(mem_pool_id_t pool, uint64_t address, uint64_t pages) {
    uint64_t bytes;
    uint64_t end;
    const mem_pool_t *record;
    if ((uint32_t)pool >= MEM_MAX_POOLS || address == 0 || pages == 0) {
        return 0;
    }
    if ((address & (MEM_PAGE_SIZE - 1ULL)) != 0) {
        return 0;
    }
    if (pages > (~0ULL / MEM_PAGE_SIZE)) {
        return 0;
    }
    bytes = pages * MEM_PAGE_SIZE;
    if (address > (~0ULL - bytes)) {
        return 0;
    }
    end = address + bytes;
    if (end <= address) {
        return 0;
    }
    if (pool == MEM_POOL_DMA && (address >= MEM_DMA_LIMIT || end > MEM_DMA_LIMIT)) {
        return 0;
    }
    if (pool == MEM_POOL_NORMAL && (address < MEM_DMA_LIMIT || end > MEM_HIGH_LIMIT || address >= MEM_HIGH_LIMIT)) {
        return 0;
    }
    if (pool == MEM_POOL_HIGH && address < MEM_HIGH_LIMIT) {
        return 0;
    }
    record = &pool_table[(uint32_t)pool];
    if (record->base_addr != 0 && address < record->base_addr && pool != MEM_POOL_DEVICE) {
        return 0;
    }
    if (record->limit_addr > record->base_addr && end > record->limit_addr && pool != MEM_POOL_DEVICE) {
        return 0;
    }
    if (pool == MEM_POOL_DEVICE) {
        if (record->limit_addr > record->base_addr && address >= record->base_addr && end > record->limit_addr) {
            return 0;
        }
        if (record->limit_addr > record->base_addr && address < record->base_addr && end > record->base_addr) {
            return 0;
        }
    }
    return 1;
}

int mem_pool_range_ok(mem_pool_id_t pool, uint64_t address, uint64_t pages) {
    return mem_extent_bounds_ok(pool, address, pages);
}

int mem_bind_frame_mapping(uint64_t phys, uint64_t pages, uint64_t *virt_out, uint64_t *dma_out) {
    uint64_t i;
    if (phys == 0 || pages == 0 || virt_out == 0 || dma_out == 0) {
        return -1;
    }
    for (i = 0; i < pages; i++) {
        uint64_t frame = phys + i * MEM_PAGE_SIZE;
        void *virt = vmm_phys_to_virt(frame);
        if (virt == 0 || vmm_virt_to_phys(virt) != frame) {
            return -1;
        }
        if (vmm_get_kernel_pml4() != 0 && i == 0) {
            *virt_out = (uint64_t)(uintptr_t)virt;
        }
    }
    *virt_out = (uint64_t)(uintptr_t)vmm_phys_to_virt(phys);
    *dma_out = phys;
    return *virt_out == 0 ? -1 : 0;
}

void mem_map_register_locked(void) {
    struct limine_memmap_response *map;
    uint64_t i;
    region_count = 0;
    map = memmap_request.response;
    if (map != 0 && map->entries != 0) {
        for (i = 0; i < map->entry_count; i++) {
            const struct limine_memmap_entry *entry = map->entries[i];
            mem_pool_id_t pool;
            const char *kind;
            if (entry == 0) {
                continue;
            }
            pool = classify_pool(entry->base, entry->type);
            kind = kind_name(entry->type);
            add_region(entry->base, entry->length, pool, kind);
            if (entry->type == LIMINE_MEMMAP_USABLE) {
                account_usable_span(entry->base, entry->length);
            } else if (pool == MEM_POOL_DEVICE) {
                pool_table[MEM_POOL_DEVICE].total_bytes += entry->length;
                if (entry->length != 0 && entry->base <= (~0ULL - entry->length)) {
                    if (pool_limit[MEM_POOL_DEVICE] == 0 || entry->base < pool_cursor[MEM_POOL_DEVICE]) {
                        pool_cursor[MEM_POOL_DEVICE] = entry->base;
                    }
                    if (entry->base + entry->length > pool_limit[MEM_POOL_DEVICE]) {
                        pool_limit[MEM_POOL_DEVICE] = entry->base + entry->length;
                    }
                    pool_table[MEM_POOL_DEVICE].base_addr = pool_cursor[MEM_POOL_DEVICE];
                    pool_table[MEM_POOL_DEVICE].limit_addr = pool_limit[MEM_POOL_DEVICE];
                }
            }
        }
    }
}

uint32_t mem_map_region_count(void) {
    uint32_t n;
    spinlock_acquire(&mem_lock);
    n = region_count;
    spinlock_release(&mem_lock);
    return n;
}

const mem_pool_t *mem_map_get_pool(uint32_t idx) {
    if (idx >= MEM_MAX_POOLS) {
        return 0;
    }
    return &pool_table[idx];
}

const mem_region_t *mem_map_get_region(uint32_t idx) {
    if (idx >= region_count) {
        return 0;
    }
    return &region_table[idx];
}

int mem_map_pool_info(mem_pool_id_t pool, mem_pool_t *out) {
    if ((uint32_t)pool >= MEM_MAX_POOLS || out == 0) {
        return -1;
    }
    spinlock_acquire(&mem_lock);
    *out = pool_table[(uint32_t)pool];
    spinlock_release(&mem_lock);
    return 0;
}
