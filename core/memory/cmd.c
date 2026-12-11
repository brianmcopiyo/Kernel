#include "pool.h"
#include "../shell.h"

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

static void print_pools(void) {
    uint32_t i;
    for (i = 0; i < MEM_MAX_POOLS; i++) {
        mem_pool_t pool;
        uint32_t fragments;
        uint64_t cached;
        spinlock_acquire(&mem_lock);
        pool = pool_table[i];
        fragments = mem_count_cached((mem_pool_id_t)i);
        cached = mem_cached_bytes((mem_pool_id_t)i);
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
        fragments = mem_count_cached(region.pool);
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
        fragments += mem_count_cached((mem_pool_id_t)i);
        cached += mem_cached_bytes((mem_pool_id_t)i);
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

int mem_command_execute(const char *line) {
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
