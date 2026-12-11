#include "vmm.h"
#include "pmm.h"
#include "../arch/x86_64/cpu.h"

#define PTE_ADDR_MASK 0x000FFFFFFFFFF000ULL
#define TABLE_ENTRIES 512ULL

static uint64_t hhdm_offset = 0;
static uint64_t *kernel_pml4 = NULL;

static void zero_page(void *virt) {
    uint8_t *bytes = (uint8_t *)virt;
    for (size_t i = 0; i < PAGE_SIZE; i++) {
        bytes[i] = 0;
    }
}

static uint64_t *ensure_next_table(uint64_t *table, size_t index, uint64_t flags) {
    uint64_t entry = table[index];
    if ((entry & PTE_PRESENT) != 0) {
        uint64_t next_phys = entry & PTE_ADDR_MASK;
        return (uint64_t *)vmm_phys_to_virt(next_phys);
    }

    void *new_phys = pmm_alloc_page();
    if (new_phys == NULL) {
        return NULL;
    }

    void *new_virt = vmm_phys_to_virt((uint64_t)(uintptr_t)new_phys);
    zero_page(new_virt);

    uint64_t table_flags = PTE_PRESENT | PTE_WRITABLE;
    if ((flags & PTE_USER) != 0) {
        table_flags |= PTE_USER;
    }

    table[index] = ((uint64_t)(uintptr_t)new_phys & PTE_ADDR_MASK) | table_flags;
    return (uint64_t *)new_virt;
}

static void invlpg(uint64_t addr) {
    __asm__ volatile ("invlpg (%0)" : : "r"(addr) : "memory");
}

void vmm_init(const struct limine_hhdm_request *hhdm, const struct limine_memmap_response *memmap) {
    (void)memmap;
    if (hhdm != NULL && hhdm->response != NULL) {
        hhdm_offset = hhdm->response->offset;
    }
    kernel_pml4 = (uint64_t *)vmm_phys_to_virt(cpu_read_cr3() & PTE_ADDR_MASK);
}

uint64_t vmm_get_hhdm_offset(void) {
    return hhdm_offset;
}

void *vmm_phys_to_virt(uint64_t phys_addr) {
    return (void *)(uintptr_t)(phys_addr + hhdm_offset);
}

uint64_t vmm_virt_to_phys(const void *virt_addr) {
    uint64_t addr = (uint64_t)(uintptr_t)virt_addr;
    if (addr >= hhdm_offset) {
        return addr - hhdm_offset;
    }
    return addr;
}

uint64_t *vmm_get_kernel_pml4(void) {
    return kernel_pml4;
}

int vmm_map_page(uint64_t *pml4, uint64_t virt_addr, uint64_t phys_addr, uint64_t flags) {
    if (pml4 == NULL) {
        return -1;
    }

    size_t pml4_idx = (virt_addr >> 39) & 0x1FFULL;
    size_t pdpt_idx = (virt_addr >> 30) & 0x1FFULL;
    size_t pd_idx = (virt_addr >> 21) & 0x1FFULL;
    size_t pt_idx = (virt_addr >> 12) & 0x1FFULL;

    uint64_t *pdpt = ensure_next_table(pml4, pml4_idx, flags);
    if (pdpt == NULL) {
        return -1;
    }

    uint64_t *pd = ensure_next_table(pdpt, pdpt_idx, flags);
    if (pd == NULL) {
        return -1;
    }

    uint64_t *pt = ensure_next_table(pd, pd_idx, flags);
    if (pt == NULL) {
        return -1;
    }

    if (virt_addr >= 0xffff800000000000ULL || pml4 == kernel_pml4) {
        flags &= ~PTE_USER;
    }
    pt[pt_idx] = (phys_addr & PTE_ADDR_MASK) | (flags & ~PTE_ADDR_MASK) | PTE_PRESENT;
    invlpg(virt_addr);
    return 0;
}

void vmm_unmap_page(uint64_t *pml4, uint64_t virt_addr) {
    if (pml4 == NULL) {
        return;
    }

    size_t pml4_idx = (virt_addr >> 39) & 0x1FFULL;
    size_t pdpt_idx = (virt_addr >> 30) & 0x1FFULL;
    size_t pd_idx = (virt_addr >> 21) & 0x1FFULL;
    size_t pt_idx = (virt_addr >> 12) & 0x1FFULL;

    if ((pml4[pml4_idx] & PTE_PRESENT) == 0) {
        return;
    }
    uint64_t *pdpt = (uint64_t *)vmm_phys_to_virt(pml4[pml4_idx] & PTE_ADDR_MASK);

    if ((pdpt[pdpt_idx] & PTE_PRESENT) == 0) {
        return;
    }
    uint64_t *pd = (uint64_t *)vmm_phys_to_virt(pdpt[pdpt_idx] & PTE_ADDR_MASK);

    if ((pd[pd_idx] & PTE_PRESENT) == 0) {
        return;
    }
    uint64_t *pt = (uint64_t *)vmm_phys_to_virt(pd[pd_idx] & PTE_ADDR_MASK);

    pt[pt_idx] = 0;
    invlpg(virt_addr);
}

int vmm_page_mapped(uint64_t virt_addr) {
    if (kernel_pml4 == NULL) {
        return 0;
    }
    size_t pml4_idx = (virt_addr >> 39) & 0x1FFULL;
    size_t pdpt_idx = (virt_addr >> 30) & 0x1FFULL;
    size_t pd_idx = (virt_addr >> 21) & 0x1FFULL;
    size_t pt_idx = (virt_addr >> 12) & 0x1FFULL;
    if ((kernel_pml4[pml4_idx] & PTE_PRESENT) == 0) {
        return 0;
    }
    uint64_t *pdpt = (uint64_t *)vmm_phys_to_virt(kernel_pml4[pml4_idx] & PTE_ADDR_MASK);
    if ((pdpt[pdpt_idx] & PTE_PRESENT) == 0) {
        return 0;
    }
    if ((pdpt[pdpt_idx] & (1ULL << 7)) != 0) {
        return 1;
    }
    uint64_t *pd = (uint64_t *)vmm_phys_to_virt(pdpt[pdpt_idx] & PTE_ADDR_MASK);
    if ((pd[pd_idx] & PTE_PRESENT) == 0) {
        return 0;
    }
    if ((pd[pd_idx] & (1ULL << 7)) != 0) {
        return 1;
    }
    uint64_t *pt = (uint64_t *)vmm_phys_to_virt(pd[pd_idx] & PTE_ADDR_MASK);
    return ((pt[pt_idx] & PTE_PRESENT) != 0) ? 1 : 0;
}
