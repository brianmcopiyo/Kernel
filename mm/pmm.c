#include "pmm.h"
#include "../boot/requests.h"

static uint8_t *bitmap = NULL;
static uint64_t bitmap_phys = 0;
static uint64_t hhdm_offset = 0;
static uint64_t total_page_count = 0;
static uint64_t free_page_count = 0;
static uint64_t highest_phys_addr = 0;
static uint64_t last_alloc_index = 0;

static uint64_t align_up(uint64_t value, uint64_t align) {
    return (value + align - 1) & ~(align - 1);
}

static uint64_t align_down(uint64_t value, uint64_t align) {
    return value & ~(align - 1);
}

static void bitmap_set(uint64_t page) {
    uint64_t byte_idx = page / 8;
    uint8_t bit_mask = (uint8_t)(1U << (page % 8));
    if ((bitmap[byte_idx] & bit_mask) == 0) {
        bitmap[byte_idx] |= bit_mask;
        if (free_page_count > 0) {
            free_page_count--;
        }
    }
}

static void bitmap_clear(uint64_t page) {
    uint64_t byte_idx = page / 8;
    uint8_t bit_mask = (uint8_t)(1U << (page % 8));
    if ((bitmap[byte_idx] & bit_mask) != 0) {
        bitmap[byte_idx] &= (uint8_t)~bit_mask;
        free_page_count++;
    }
}

static int bitmap_test(uint64_t page) {
    uint64_t byte_idx = page / 8;
    uint8_t bit_mask = (uint8_t)(1U << (page % 8));
    return (bitmap[byte_idx] & bit_mask) != 0;
}

static void mark_region_used(uint64_t base, uint64_t length) {
    uint64_t start_page = align_down(base, PMM_PAGE_SIZE) / PMM_PAGE_SIZE;
    uint64_t end_page = align_up(base + length, PMM_PAGE_SIZE) / PMM_PAGE_SIZE;

    for (uint64_t page = start_page; page < end_page && page < total_page_count; page++) {
        bitmap_set(page);
    }
}

static void mark_region_free(uint64_t base, uint64_t length) {
    uint64_t start_page = align_up(base, PMM_PAGE_SIZE) / PMM_PAGE_SIZE;
    uint64_t end_page = align_down(base + length, PMM_PAGE_SIZE) / PMM_PAGE_SIZE;

    for (uint64_t page = start_page; page < end_page && page < total_page_count; page++) {
        bitmap_clear(page);
    }
}

void pmm_init(const struct limine_memmap_response *memmap) {
    if (memmap == NULL || memmap->entry_count == 0) {
        return;
    }

    for (uint64_t i = 0; i < memmap->entry_count; i++) {
        const struct limine_memmap_entry *entry = memmap->entries[i];
        uint64_t top = entry->base + entry->length;
        if (entry->type == LIMINE_MEMMAP_USABLE ||
            entry->type == LIMINE_MEMMAP_BOOTLOADER_RECLAIMABLE ||
            entry->type == LIMINE_MEMMAP_EXECUTABLE_AND_MODULES) {
            if (top > highest_phys_addr) {
                highest_phys_addr = top;
            }
        }
    }

    total_page_count = align_up(highest_phys_addr, PMM_PAGE_SIZE) / PMM_PAGE_SIZE;
    uint64_t bitmap_bytes = align_up(total_page_count / 8, PMM_PAGE_SIZE);
    if (bitmap_bytes == 0) {
        bitmap_bytes = PMM_PAGE_SIZE;
    }

    if (hhdm_request.response == NULL) {
        return;
    }
    hhdm_offset = hhdm_request.response->offset;

    for (uint64_t i = 0; i < memmap->entry_count; i++) {
        const struct limine_memmap_entry *entry = memmap->entries[i];
        if (entry->type == LIMINE_MEMMAP_USABLE && entry->length >= bitmap_bytes) {
            bitmap_phys = entry->base;
            bitmap = (uint8_t *)(uintptr_t)(bitmap_phys + hhdm_offset);
            break;
        }
    }

    if (bitmap == NULL) {
        return;
    }

    for (uint64_t i = 0; i < bitmap_bytes; i++) {
        bitmap[i] = 0xFFU;
    }
    free_page_count = 0;

    for (uint64_t i = 0; i < memmap->entry_count; i++) {
        const struct limine_memmap_entry *entry = memmap->entries[i];
        if (entry->type == LIMINE_MEMMAP_USABLE) {
            mark_region_free(entry->base, entry->length);
        }
    }

    mark_region_used(0, PMM_PAGE_SIZE);
    mark_region_used(bitmap_phys, bitmap_bytes);
    last_alloc_index = 1;
}

void *pmm_alloc_pages(size_t count) {
    if (bitmap == NULL || count == 0 || count > free_page_count) {
        return NULL;
    }

    uint64_t run_start = 0;
    size_t run_length = 0;

    for (uint64_t pass = 0; pass < 2; pass++) {
        uint64_t start = (pass == 0) ? last_alloc_index : 1;
        uint64_t limit = (pass == 0) ? total_page_count : last_alloc_index;
        run_length = 0;

        for (uint64_t page = start; page < limit; page++) {
            if (!bitmap_test(page)) {
                if (run_length == 0) {
                    run_start = page;
                }
                run_length++;
                if (run_length == count) {
                    for (uint64_t p = run_start; p < run_start + count; p++) {
                        bitmap_set(p);
                    }
                    last_alloc_index = run_start + count;
                    return (void *)(uintptr_t)(run_start * PMM_PAGE_SIZE);
                }
            } else {
                run_length = 0;
            }
        }
    }

    return NULL;
}

void *pmm_alloc_page(void) {
    return pmm_alloc_pages(1);
}

void pmm_free_pages(void *addr, size_t count) {
    if (bitmap == NULL || addr == NULL || count == 0) {
        return;
    }

    uint64_t phys = (uint64_t)(uintptr_t)addr;
    if ((phys % PMM_PAGE_SIZE) != 0) {
        return;
    }

    uint64_t start_page = phys / PMM_PAGE_SIZE;
    for (uint64_t i = 0; i < count && (start_page + i) < total_page_count; i++) {
        bitmap_clear(start_page + i);
    }

    if (start_page < last_alloc_index) {
        last_alloc_index = start_page;
    }
}

void pmm_free_page(void *addr) {
    pmm_free_pages(addr, 1);
}

struct pmm_stats pmm_get_stats(void) {
    struct pmm_stats stats;
    stats.total_pages = total_page_count;
    stats.free_pages = free_page_count;
    stats.used_pages = total_page_count - free_page_count;
    stats.highest_address = highest_phys_addr;
    return stats;
}
