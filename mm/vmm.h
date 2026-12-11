#ifndef MM_VMM_H
#define MM_VMM_H

#include <stddef.h>
#include <stdint.h>
#include "../boot/limine.h"

#define PAGE_SIZE 4096ULL
#define PTE_PRESENT (1ULL << 0)
#define PTE_WRITABLE (1ULL << 1)
#define PTE_USER (1ULL << 2)
#define PTE_WRITE_THROUGH (1ULL << 3)
#define PTE_CACHE_DISABLE (1ULL << 4)
#define PTE_NO_EXECUTE (1ULL << 63)

void vmm_init(const struct limine_hhdm_request *hhdm, const struct limine_memmap_response *memmap);
uint64_t vmm_get_hhdm_offset(void);
void *vmm_phys_to_virt(uint64_t phys_addr);
uint64_t vmm_virt_to_phys(const void *virt_addr);
int vmm_map_page(uint64_t *pml4, uint64_t virt_addr, uint64_t phys_addr, uint64_t flags);
void vmm_unmap_page(uint64_t *pml4, uint64_t virt_addr);
uint64_t *vmm_get_kernel_pml4(void);
int vmm_page_mapped(uint64_t virt_addr);

#endif
