#include <stddef.h>
#include "../arch/x86_64/cpu.h"
#include "../arch/x86_64/gdt.h"
#include "../arch/x86_64/idt.h"
#include "../arch/x86_64/pic.h"
#include "../arch/x86_64/pit.h"
#include "../block/block.h"
#include "../boot/requests.h"
#include "../drivers/serial/uart16550.h"
#include "../drivers/gpu/framebuffer.h"
#include "../drivers/gpu/font.h"
#include "../drivers/console/console.h"
#include "../drivers/input/ps2_keyboard.h"
#include "../drivers/pci/pci.h"
#include "../drivers/storage/ahci.h"
#include "../fs/vfs.h"
#include "../net/net.h"
#include "../mm/pmm.h"
#include "../mm/vmm.h"
#include "../mm/heap.h"
#include "shell.h"
#include "smp.h"
#include "memory.h"
#include "gpu.h"

#define KERNEL_HEAP_PAGES 64
#define PIT_TICK_HZ 100U

void kmain(void) {
    uart16550_init(COM1_BASE_PORT);
    uart16550_puts(COM1_BASE_PORT, "Kernel initialized.\n");

    if (LIMINE_BASE_REVISION_SUPPORTED(limine_base_revision) == 0) {
        uart16550_puts(COM1_BASE_PORT, "Unsupported Limine base revision.\n");
        cpu_halt_forever();
    }

    gdt_init();
    uart16550_puts(COM1_BASE_PORT, "GDT loaded.\n");

    idt_init();
    uart16550_puts(COM1_BASE_PORT, "IDT loaded.\n");

    pmm_init(memmap_request.response);
    uart16550_puts(COM1_BASE_PORT, "PMM initialized.\n");

    vmm_init((const struct limine_hhdm_request *)&hhdm_request, memmap_request.response);
    void *heap_phys = pmm_alloc_pages(KERNEL_HEAP_PAGES);
    if (heap_phys != NULL) {
        void *heap_virt = vmm_phys_to_virt((uint64_t)(uintptr_t)heap_phys);
        heap_init(heap_virt, KERNEL_HEAP_PAGES * PAGE_SIZE);
        uart16550_puts(COM1_BASE_PORT, "VMM and heap initialized.\n");
    }

    if (framebuffer_init(framebuffer_request.response) == 0) {
        uart16550_puts(COM1_BASE_PORT, "Framebuffer initialized.\n");
    }

    console_init(0xE6EDF3U, 0x141820U);
    uart16550_puts(COM1_BASE_PORT, "Console font initialized.\n");

    smp_init();
    uart16550_puts(COM1_BASE_PORT, "SMP initialized.\n");

    mem_init();
    uart16550_puts(COM1_BASE_PORT, "Memory pools initialized.\n");

    pci_init();
    uart16550_puts(COM1_BASE_PORT, "PCI bus scanned.\n");

    gpu_init();
    uart16550_puts(COM1_BASE_PORT, "GPU adapters initialized.\n");

    if (net_init() == 0) {
        uart16550_puts(COM1_BASE_PORT, "Network initialized.\n");
    }

    if (ahci_init() == 0) {
        uart16550_puts(COM1_BASE_PORT, "AHCI initialized.\n");
    }

    if (block_get_count() > 0 && vfs_mount_block(0) == 0) {
        uart16550_puts(COM1_BASE_PORT, "Filesystem mounted.\n");
    }

    struct pmm_stats stats = pmm_get_stats();
    console_puts("Free pages: ");
    console_put_dec(stats.free_pages);
    console_puts("\n");

    pic_init();
    pit_init(PIT_TICK_HZ);
    ps2_keyboard_set_callback(shell_handle_char);
    ps2_keyboard_init();
    cpu_enable_interrupts();
    console_puts("PIT and interrupts enabled.\n");

    shell_init();

    for (;;) {
        cpu_halt();
    }
}
