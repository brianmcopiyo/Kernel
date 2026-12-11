#include "memory.h"
#include "shell.h"
#include "../boot/requests.h"
#include "../mm/pmm.h"
#include "../mm/vmm.h"

#define MEM_DMA_LIMIT 0x1000000ULL
#define MEM_HIGH_LIMIT 0x100000000ULL

static mem_pool_t pool_table[MEM_MAX_POOLS];
static mem_region_t region_table[MEM_MAX_REGIONS];
static uint32_t region_count = 0;
static uint64_t pool_cursor[MEM_MAX_POOLS];
static uint64_t pool_limit[MEM_MAX_POOLS];
static mem_alloc_record_t alloc_table[MEM_MAX_ALLOCS];
static uint32_t alloc_sequence = 0;
static int memory_ready = 0;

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

static void account_usable(mem_pool_id_t pool, uint64_t base, uint64_t length) {
    uint32_t idx = (uint32_t)pool;
    pool_table[idx].total_bytes += length;
    if (pool_cursor[idx] == 0 && pool_limit[idx] == 0) {
        pool_cursor[idx] = base;
        pool_limit[idx] = base + length;
    } else if (base + length > pool_limit[idx] && pool_cursor[idx] + pool_table[idx].used_bytes >= pool_limit[idx]) {
        pool_limit[idx] = base + length;
    }
}

void mem_init(void) {
    struct limine_memmap_response *map;
    uint64_t i;
    if (memory_ready) {
        return;
    }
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
        pool_table[i].total_bytes = 0;
        pool_table[i].used_bytes = 0;
        pool_table[i].free_bytes = 0;
        pool_table[i].allocated_bytes = 0;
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
        alloc_table[i].sequence = 0;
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
                account_usable(pool, entry->base, entry->length);
            } else if (pool == MEM_POOL_DEVICE) {
                pool_table[MEM_POOL_DEVICE].total_bytes += entry->length;
                if (pool_cursor[MEM_POOL_DEVICE] == 0 && pool_limit[MEM_POOL_DEVICE] == 0) {
                    pool_cursor[MEM_POOL_DEVICE] = entry->base;
                    pool_limit[MEM_POOL_DEVICE] = entry->base + entry->length;
                }
            }
        }
    }
    for (i = 0; i < MEM_MAX_POOLS; i++) {
        refresh_pool_free((uint32_t)i);
    }
    memory_ready = 1;
}

uint32_t mem_pool_count(void) {
    return MEM_MAX_POOLS;
}

uint32_t mem_region_count(void) {
    return region_count;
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
    *out = pool_table[(uint32_t)pool];
    return 0;
}

static int find_free_record(void) {
    uint32_t i;
    for (i = 0; i < MEM_MAX_ALLOCS; i++) {
        if (!alloc_table[i].active) {
            return (int)i;
        }
    }
    return -1;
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
    uint64_t pages;
    uint64_t charged;
    int slot;
    void *phys_ptr;
    uint64_t phys;
    if ((uint32_t)pool >= MEM_MAX_POOLS || bytes == 0) {
        return 0;
    }
    idx = (uint32_t)pool;
    if (pool_table[idx].total_bytes == 0) {
        return 0;
    }
    pages = (bytes + (PMM_PAGE_SIZE - 1ULL)) / PMM_PAGE_SIZE;
    if (pages == 0 || pages > (~0ULL / PMM_PAGE_SIZE)) {
        return 0;
    }
    charged = pages * PMM_PAGE_SIZE;
    if (charged < bytes || charged > pool_table[idx].free_bytes || charged > pool_table[idx].total_bytes) {
        return 0;
    }
    slot = find_free_record();
    if (slot < 0) {
        return 0;
    }
    phys_ptr = pages == 1 ? pmm_alloc_page() : pmm_alloc_pages((size_t)pages);
    if (phys_ptr == 0) {
        return 0;
    }
    phys = (uint64_t)(uintptr_t)phys_ptr;
    if (phys == 0) {
        return 0;
    }
    clear_extent(phys, charged);
    alloc_table[slot].pool = pool;
    alloc_table[slot].offset = phys;
    alloc_table[slot].bytes = bytes;
    alloc_table[slot].charged = charged;
    alloc_table[slot].pages = pages;
    alloc_table[slot].address = phys;
    alloc_table[slot].sequence = ++alloc_sequence;
    alloc_table[slot].active = 1;
    pool_table[idx].used_bytes += charged;
    pool_table[idx].alloc_count++;
    pool_cursor[idx] = phys;
    refresh_pool_free(idx);
    return phys;
}

int mem_pool_free(mem_pool_id_t pool, uint64_t bytes) {
    uint32_t idx;
    int found = -1;
    uint32_t i;
    mem_alloc_record_t *record;
    if ((uint32_t)pool >= MEM_MAX_POOLS || bytes == 0) {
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
        return -1;
    }
    record = &alloc_table[found];
    if (record->charged > pool_table[idx].used_bytes) {
        return -1;
    }
    if (record->pages == 1) {
        pmm_free_page((void *)(uintptr_t)record->address);
    } else if (record->pages > 1) {
        pmm_free_pages((void *)(uintptr_t)record->address, (size_t)record->pages);
    }
    pool_table[idx].used_bytes -= record->charged;
    if (pool_table[idx].alloc_count > 0) {
        pool_table[idx].alloc_count--;
    }
    record->active = 0;
    record->bytes = 0;
    record->charged = 0;
    record->pages = 0;
    record->address = 0;
    record->offset = 0;
    refresh_pool_free(idx);
    return 0;
}

static void print_pools(void) {
    uint32_t i;
    for (i = 0; i < MEM_MAX_POOLS; i++) {
        const mem_pool_t *pool = &pool_table[i];
        emit_amber("pool ");
        emit_green(pool->name);
        emit_amber(" total ");
        emit_green_u64(pool->total_bytes);
        emit_amber(" used ");
        emit_green_u64(pool->used_bytes);
        emit_amber(" free ");
        emit_green_u64(pool->free_bytes);
        emit_amber(" allocated ");
        emit_green_u64(pool->allocated_bytes);
        emit_amber(" allocs ");
        emit_green_u64(pool->alloc_count);
        emit_newline();
    }
}

static void print_extents(void) {
    uint32_t i;
    uint32_t shown = 0;
    for (i = 0; i < MEM_MAX_ALLOCS; i++) {
        const mem_alloc_record_t *record = &alloc_table[i];
        if (!record->active) {
            continue;
        }
        emit_amber("extent ");
        emit_green_u64(i);
        emit_amber(" pool ");
        emit_green(pool_table[(uint32_t)record->pool].name);
        emit_amber(" addr ");
        emit_green_hex(record->address);
        emit_amber(" bytes ");
        emit_green_u64(record->bytes);
        emit_amber(" pages ");
        emit_green_u64(record->pages);
        emit_newline();
        shown++;
    }
    emit_amber("extents ");
    emit_green_u64(shown);
    emit_newline();
}

static void print_regions(void) {
    uint32_t i;
    for (i = 0; i < region_count; i++) {
        const mem_region_t *region = &region_table[i];
        emit_amber("region ");
        emit_green_u64(i);
        emit_amber(" pool ");
        emit_green(pool_table[(uint32_t)region->pool].name);
        emit_amber(" kind ");
        emit_green(region->kind);
        emit_amber(" base ");
        emit_green_hex(region->base);
        emit_amber(" virt ");
        emit_green_hex(region->virt_base);
        emit_amber(" size ");
        emit_green_u64(region->length);
        emit_newline();
    }
}

static void print_info(void) {
    uint64_t total = 0;
    uint64_t used = 0;
    uint64_t free_bytes = 0;
    uint32_t i;
    for (i = 0; i < MEM_MAX_POOLS; i++) {
        total += pool_table[i].total_bytes;
        used += pool_table[i].used_bytes;
        free_bytes += pool_table[i].free_bytes;
    }
    emit_amber("pools ");
    emit_green_u64(MEM_MAX_POOLS);
    emit_amber(" regions ");
    emit_green_u64(region_count);
    emit_amber(" total ");
    emit_green_u64(total);
    emit_amber(" used ");
    emit_green_u64(used);
    emit_amber(" free ");
    emit_green_u64(free_bytes);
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
