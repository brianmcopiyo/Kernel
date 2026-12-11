#include "memory.h"
#include "shell.h"
#include "smp.h"
#include "../boot/requests.h"
#include "../mm/pmm.h"
#include "../mm/vmm.h"

#define MEM_DMA_LIMIT 0x1000000ULL
#define MEM_HIGH_LIMIT 0x100000000ULL

static spinlock_t mem_lock;
static mem_pool_t pool_table[MEM_MAX_POOLS];
static mem_region_t region_table[MEM_MAX_REGIONS];
static uint32_t region_count = 0;
static uint64_t pool_cursor[MEM_MAX_POOLS];
static uint64_t pool_limit[MEM_MAX_POOLS];
static mem_alloc_record_t alloc_table[MEM_MAX_ALLOCS];
static uint32_t alloc_sequence = 0;
static int memory_ready = 0;
static uint64_t held_runs[2048];

static int find_free_record(void);

static int text_equal(const char *a, const char *b) {
    size_t i = 0;
    if (a == 0 || b == 0) {
        return 0;
    }
    while (a[i] && b[i]) {
        if (a[i] != b[i]) {
            return 0;
        }
        i++;
    }
    return a[i] == b[i];
}

static int text_starts(const char *s, const char *p) {
    size_t i = 0;
    if (s == 0 || p == 0) {
        return 0;
    }
    while (p[i]) {
        if (s[i] != p[i]) {
            return 0;
        }
        i++;
    }
    return 1;
}

static uint64_t parse_u64(const char *s) {
    uint64_t v = 0;
    if (s == 0) {
        return 0;
    }
    while (*s == ' ') {
        s++;
    }
    while (*s >= '0' && *s <= '9') {
        v = v * 10ULL + (uint64_t)(*s - '0');
        s++;
    }
    return v;
}

static int parse_pool_name(const char *tok, mem_pool_id_t *out_pool) {
    if (tok == 0 || out_pool == 0) {
        return -1;
    }
    if (text_equal(tok, "dma") || text_equal(tok, "0")) {
        *out_pool = MEM_POOL_DMA;
        return 0;
    }
    if (text_equal(tok, "normal") || text_equal(tok, "1")) {
        *out_pool = MEM_POOL_NORMAL;
        return 0;
    }
    if (text_equal(tok, "high") || text_equal(tok, "2")) {
        *out_pool = MEM_POOL_HIGH;
        return 0;
    }
    if (text_equal(tok, "device") || text_equal(tok, "3")) {
        *out_pool = MEM_POOL_DEVICE;
        return 0;
    }
    return -1;
}

static void emit_amber(const char *s) {
    if (!shell_is_capturing()) {
        shell_emit_raw_puts("\x1b[38;2;210;153;34m");
    }
    shell_emit_raw_puts(s);
}

static void emit_green(const char *s) {
    if (!shell_is_capturing()) {
        shell_emit_raw_puts("\x1b[38;2;126;231;135m");
    }
    shell_emit_raw_puts(s);
}

static void emit_green_u64(uint64_t v) {
    if (!shell_is_capturing()) {
        shell_emit_raw_puts("\x1b[38;2;126;231;135m");
    }
    shell_emit_raw_put_dec(v);
}

static void emit_green_hex(uint64_t v) {
    static const char hex_chars[] = "0123456789abcdef";
    char buf[19];
    int i;
    if (!shell_is_capturing()) {
        shell_emit_raw_puts("\x1b[38;2;126;231;135m");
    }
    buf[0] = '0';
    buf[1] = 'x';
    for (i = 0; i < 16; i++) {
        buf[2 + i] = hex_chars[(v >> ((15 - i) * 4)) & 0xFULL];
    }
    buf[18] = '\0';
    shell_emit_raw_puts(buf);
}

static void emit_newline(void) {
    shell_emit_raw_putc('\n');
}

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

static void refresh_pool_free(uint32_t idx) {
    if (pool_table[idx].used_bytes > pool_table[idx].total_bytes) {
        pool_table[idx].used_bytes = pool_table[idx].total_bytes;
    }
    pool_table[idx].free_bytes = pool_table[idx].total_bytes - pool_table[idx].used_bytes;
    pool_table[idx].allocated_bytes = pool_table[idx].used_bytes;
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

static int extent_bounds_ok(mem_pool_id_t pool, uint64_t address, uint64_t pages) {
    uint64_t bytes;
    uint64_t end;
    const mem_pool_t *record;
    if ((uint32_t)pool >= MEM_MAX_POOLS || address == 0 || pages == 0) {
        return 0;
    }
    if ((address & (PMM_PAGE_SIZE - 1ULL)) != 0) {
        return 0;
    }
    if (pages > (~0ULL / PMM_PAGE_SIZE)) {
        return 0;
    }
    bytes = pages * PMM_PAGE_SIZE;
    if (address > (~0ULL - bytes)) {
        return 0;
    }
    end = address + bytes;
    if (end <= address) {
        return 0;
    }
    if (pool == MEM_POOL_DMA && end > MEM_DMA_LIMIT) {
        return 0;
    }
    if (pool == MEM_POOL_NORMAL && (address < MEM_DMA_LIMIT || address >= MEM_HIGH_LIMIT)) {
        return 0;
    }
    if (pool == MEM_POOL_HIGH && address < MEM_HIGH_LIMIT) {
        return 0;
    }
    record = &pool_table[(uint32_t)pool];
    if (record->limit_addr > record->base_addr && pool == MEM_POOL_DEVICE) {
        if (address < record->base_addr && end > MEM_DMA_LIMIT) {
            return 1;
        }
    }
    return 1;
}

static int pool_range_ok(mem_pool_id_t pool, uint64_t address, uint64_t pages) {
    return extent_bounds_ok(pool, address, pages);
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
        if (pool_range_ok(pool, phys, pages)) {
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
    int slot = find_free_record();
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

void mem_init(void) {
    struct limine_memmap_response *map;
    uint64_t i;
    if (memory_ready) {
        return;
    }
    spinlock_init(&mem_lock);
    spinlock_acquire(&mem_lock);
    region_count = 0;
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
    for (i = 0; i < MEM_MAX_POOLS; i++) {
        refresh_pool_free((uint32_t)i);
    }
    memory_ready = 1;
    spinlock_release(&mem_lock);
}

uint32_t mem_pool_count(void) {
    return MEM_MAX_POOLS;
}

uint32_t mem_region_count(void) {
    uint32_t n;
    spinlock_acquire(&mem_lock);
    n = region_count;
    spinlock_release(&mem_lock);
    return n;
}

const mem_pool_t *mem_get_pool(uint32_t idx) {
    if (idx >= MEM_MAX_POOLS) {
        return 0;
    }
    return &pool_table[idx];
}

const mem_region_t *mem_get_region(uint32_t idx) {
    if (idx >= region_count) {
        return 0;
    }
    return &region_table[idx];
}

int mem_pool_info(mem_pool_id_t pool, mem_pool_t *out) {
    if ((uint32_t)pool >= MEM_MAX_POOLS || out == 0) {
        return -1;
    }
    spinlock_acquire(&mem_lock);
    *out = pool_table[(uint32_t)pool];
    spinlock_release(&mem_lock);
    return 0;
}

static int find_free_record(void) {
    uint32_t i;
    for (i = 0; i < MEM_MAX_ALLOCS; i++) {
        if (!alloc_table[i].active && !alloc_table[i].cached) {
            return (int)i;
        }
    }
    return -1;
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

static int take_cached_extent(mem_pool_id_t pool, uint64_t pages, uint64_t *out_phys) {
    int best = -1;
    uint32_t i;
    for (i = 0; i < MEM_MAX_ALLOCS; i++) {
        if (alloc_table[i].cached && alloc_table[i].pool == pool && alloc_table[i].pages >= pages &&
            pool_range_ok(pool, alloc_table[i].address, pages)) {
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
        int slot = find_free_record();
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

static uint32_t count_cached(mem_pool_id_t pool) {
    uint32_t i;
    uint32_t n = 0;
    for (i = 0; i < MEM_MAX_ALLOCS; i++) {
        if (alloc_table[i].cached && alloc_table[i].pool == pool) {
            n++;
        }
    }
    return n;
}

static uint64_t cached_bytes(mem_pool_id_t pool) {
    uint32_t i;
    uint64_t n = 0;
    for (i = 0; i < MEM_MAX_ALLOCS; i++) {
        if (alloc_table[i].cached && alloc_table[i].pool == pool) {
            n += alloc_table[i].pages * PMM_PAGE_SIZE;
        }
    }
    return n;
}

static int bind_frame_mapping(uint64_t phys, uint64_t pages, uint64_t *virt_out, uint64_t *dma_out) {
    uint64_t i;
    if (phys == 0 || pages == 0 || virt_out == 0 || dma_out == 0) {
        return -1;
    }
    for (i = 0; i < pages; i++) {
        uint64_t frame = phys + i * PMM_PAGE_SIZE;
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

uint64_t mem_pool_alloc(mem_pool_id_t pool, uint64_t bytes) {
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
    slot = find_free_record();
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
    if (!extent_bounds_ok(pool, phys, pages)) {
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
        if (bind_frame_mapping(phys, pages, &virt_addr, &dma_addr) != 0) {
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
    refresh_pool_free(idx);
    spinlock_release(&mem_lock);
    return phys;
}

int mem_pool_free(mem_pool_id_t pool, uint64_t bytes) {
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
        !extent_bounds_ok(pool, record->address, record->pages) ||
        record->charged != record->pages * PMM_PAGE_SIZE || check_guard(record) != 0 ||
        record->frame != record->address || record->dma_addr != record->address ||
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
    pool_table[idx].cached_bytes = cached_bytes(pool);
    refresh_pool_free(idx);
    spinlock_release(&mem_lock);
    return 0;
}

static void print_pools(void) {
    uint32_t i;
    for (i = 0; i < MEM_MAX_POOLS; i++) {
        mem_pool_t pool;
        uint32_t fragments;
        uint64_t cached;
        spinlock_acquire(&mem_lock);
        pool = pool_table[i];
        fragments = count_cached((mem_pool_id_t)i);
        cached = cached_bytes((mem_pool_id_t)i);
        spinlock_release(&mem_lock);
        emit_amber("pool ");
        emit_green(pool.name);
        emit_amber(" total ");
        emit_green_u64(pool.total_bytes);
        emit_amber(" used ");
        emit_green_u64(pool.used_bytes);
        emit_amber(" free ");
        emit_green_u64(pool.free_bytes);
        emit_amber(" allocated ");
        emit_green_u64(pool.allocated_bytes);
        emit_amber(" allocs ");
        emit_green_u64(pool.alloc_count);
        emit_amber(" fragments ");
        emit_green_u64(fragments);
        emit_amber(" cached ");
        emit_green_u64(cached);
        emit_amber(" base ");
        emit_green_hex(pool.base_addr != 0 ? pool.base_addr : pool_cursor[i]);
        emit_amber(" limit ");
        emit_green_hex(pool.limit_addr != 0 ? pool.limit_addr : pool_limit[i]);
        emit_newline();
    }
}

static void print_extents(void) {
    uint32_t i;
    uint32_t shown = 0;
    uint32_t fragments = 0;
    for (i = 0; i < MEM_MAX_ALLOCS; i++) {
        mem_alloc_record_t record;
        const char *name;
        spinlock_acquire(&mem_lock);
        record = alloc_table[i];
        name = pool_table[(uint32_t)record.pool].name;
        if (record.cached) {
            fragments++;
        }
        spinlock_release(&mem_lock);
        if (!record.active) {
            continue;
        }
        emit_amber("extent ");
        emit_green_u64(i);
        emit_amber(" pool ");
        emit_green(name);
        emit_amber(" addr ");
        emit_green_hex(record.address);
        emit_amber(" virt ");
        emit_green_hex(record.virt_addr);
        emit_amber(" dma ");
        emit_green_hex(record.dma_addr);
        emit_amber(" frame ");
        emit_green_hex(record.frame);
        emit_amber(" bytes ");
        emit_green_u64(record.bytes);
        emit_amber(" pages ");
        emit_green_u64(record.pages);
        emit_newline();
        shown++;
    }
    emit_amber("extents ");
    emit_green_u64(shown);
    emit_amber(" fragments ");
    emit_green_u64(fragments);
    emit_newline();
}

static void print_regions(void) {
    uint32_t i;
    uint32_t count;
    spinlock_acquire(&mem_lock);
    count = region_count;
    spinlock_release(&mem_lock);
    for (i = 0; i < count; i++) {
        mem_region_t region;
        const char *name;
        uint64_t free_bytes;
        uint32_t fragments;
        spinlock_acquire(&mem_lock);
        region = region_table[i];
        name = pool_table[(uint32_t)region.pool].name;
        free_bytes = pool_table[(uint32_t)region.pool].free_bytes;
        fragments = count_cached(region.pool);
        spinlock_release(&mem_lock);
        emit_amber("region ");
        emit_green_u64(i);
        emit_amber(" pool ");
        emit_green(name);
        emit_amber(" kind ");
        emit_green(region.kind);
        emit_amber(" base ");
        emit_green_hex(region.base);
        emit_amber(" virt ");
        emit_green_hex(region.virt_base);
        emit_amber(" size ");
        emit_green_u64(region.length);
        emit_amber(" free ");
        emit_green_u64(free_bytes);
        emit_amber(" fragments ");
        emit_green_u64(fragments);
        emit_newline();
    }
}

static void print_info(void) {
    uint64_t total = 0;
    uint64_t used = 0;
    uint64_t free_bytes = 0;
    uint64_t cached = 0;
    uint32_t fragments = 0;
    uint32_t extents = 0;
    uint32_t regions;
    uint32_t i;
    spinlock_acquire(&mem_lock);
    regions = region_count;
    for (i = 0; i < MEM_MAX_POOLS; i++) {
        total += pool_table[i].total_bytes;
        used += pool_table[i].used_bytes;
        free_bytes += pool_table[i].free_bytes;
        fragments += count_cached((mem_pool_id_t)i);
        cached += cached_bytes((mem_pool_id_t)i);
    }
    for (i = 0; i < MEM_MAX_ALLOCS; i++) {
        if (alloc_table[i].active) {
            extents++;
        }
    }
    spinlock_release(&mem_lock);
    emit_amber("pools ");
    emit_green_u64(MEM_MAX_POOLS);
    emit_amber(" regions ");
    emit_green_u64(regions);
    emit_amber(" extents ");
    emit_green_u64(extents);
    emit_amber(" fragments ");
    emit_green_u64(fragments);
    emit_amber(" total ");
    emit_green_u64(total);
    emit_amber(" used ");
    emit_green_u64(used);
    emit_amber(" free ");
    emit_green_u64(free_bytes);
    emit_amber(" cached ");
    emit_green_u64(cached);
    emit_newline();
}

int mem_execute_command(const char *line) {
    if (line == 0) {
        return -1;
    }
    while (*line == ' ') {
        line++;
    }
    if (text_equal(line, "mem") || text_equal(line, "mem pools")) {
        print_pools();
        print_extents();
        return 0;
    }
    if (text_equal(line, "mem info")) {
        print_info();
        print_extents();
        return 0;
    }
    if (text_equal(line, "mem regions")) {
        print_regions();
        return 0;
    }
    if (text_starts(line, "mem alloc ")) {
        const char *rest = line + 10;
        char pname[16];
        size_t i = 0;
        uint64_t bytes;
        mem_pool_id_t pid;
        uint64_t addr;
        while (*rest == ' ') {
            rest++;
        }
        while (rest[i] && rest[i] != ' ' && i + 1 < sizeof(pname)) {
            pname[i] = rest[i];
            i++;
        }
        pname[i] = '\0';
        bytes = parse_u64(rest + i);
        if (parse_pool_name(pname, &pid) != 0 || bytes == 0) {
            emit_amber("error ");
            emit_green("alloc failed");
            emit_newline();
            return -1;
        }
        addr = mem_pool_alloc(pid, bytes);
        if (addr == 0) {
            emit_amber("error ");
            emit_green("alloc failed");
            emit_newline();
            return -1;
        }
        emit_amber("allocated ");
        emit_green_u64(bytes);
        emit_amber(" pool ");
        emit_green(pool_table[(uint32_t)pid].name);
        emit_amber(" addr ");
        emit_green_hex(addr);
        emit_amber(" allocs ");
        emit_green_u64(pool_table[(uint32_t)pid].alloc_count);
        emit_newline();
        return 0;
    }
    if (text_starts(line, "mem free ")) {
        const char *rest = line + 9;
        char pname[16];
        size_t i = 0;
        uint64_t bytes;
        mem_pool_id_t pid;
        while (*rest == ' ') {
            rest++;
        }
        while (rest[i] && rest[i] != ' ' && i + 1 < sizeof(pname)) {
            pname[i] = rest[i];
            i++;
        }
        pname[i] = '\0';
        bytes = parse_u64(rest + i);
        if (parse_pool_name(pname, &pid) != 0 || mem_pool_free(pid, bytes) != 0) {
            emit_amber("error ");
            emit_green("free failed");
            emit_newline();
            return -1;
        }
        emit_amber("freed ");
        emit_green_u64(bytes);
        emit_amber(" pool ");
        emit_green(pool_table[(uint32_t)pid].name);
        emit_newline();
        return 0;
    }
    return -1;
}
