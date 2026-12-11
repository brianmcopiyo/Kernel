#ifndef MM_PMM_H
#define MM_PMM_H

#include <stddef.h>
#include <stdint.h>
#include "../boot/limine.h"

#define PMM_PAGE_SIZE 4096ULL

struct pmm_stats {
    uint64_t total_pages;
    uint64_t free_pages;
    uint64_t used_pages;
    uint64_t highest_address;
};

void pmm_init(const struct limine_memmap_response *memmap);
void *pmm_alloc_page(void);
void *pmm_alloc_pages(size_t count);
void pmm_free_page(void *addr);
void pmm_free_pages(void *addr, size_t count);
struct pmm_stats pmm_get_stats(void);

#endif
