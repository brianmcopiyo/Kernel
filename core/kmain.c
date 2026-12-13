#include <stddef.h>
#include "../arch/x86_64/cpu.h"
#include "../arch/x86_64/gdt.h"
#include "../arch/x86_64/idt.h"
#include "../arch/x86_64/pic.h"
#include "../arch/x86_64/pit.h"
#include "../block/block.h"
#include "../block/queue.h"
#include "../boot/requests.h"
#include "../drivers/serial/uart16550.h"
#include "../drivers/gpu/framebuffer.h"
#include "../drivers/gpu/font.h"
#include "../drivers/console/console.h"
#include "../drivers/input/ps2_keyboard.h"
#include "../drivers/input/ps2_mouse.h"
#include "../drivers/pci/pci.h"
#include "../drivers/storage/ahci.h"
#include "../fs/vfs.h"
#include "../net/net.h"
#include "../drivers/bus/bus.h"
#include "../drivers/bus/rtc.h"
#include "../mm/pmm.h"
#include "../mm/vmm.h"
#include "../mm/heap.h"
#include "shell.h"
#include "smp.h"
#include "sched.h"
#include "process.h"
#include "job.h"
#include "syscall.h"
#include "memory.h"
#include "gpu.h"
#include "gui.h"
#include "dma.h"
#include "audit.h"
#include "ipc.h"
#include "syncprim.h"
#include "coreinv.h"
#include "condiag.h"
#include "termout.h"
#include "klog.h"
#include "textmetric.h"
#include "termlog.h"
#include "termsess.h"
#include "termdiag.h"
#include "termhelp.h"
#include "../drivers/devreg.h"
#include "../arch/variant.h"

extern void arch_x86_64_simd_enable(void);
extern int kernel64_profile_ready(void);

#define KERNEL_HEAP_PAGES 64
#define PIT_TICK_HZ 100U

static void uart_put_dec(uint64_t value) {
    char digits[24];
    unsigned int count = 0;
    if (value == 0ULL) {
        uart16550_putc(COM1_BASE_PORT, '0');
        return;
    }
    while (value > 0ULL && count < sizeof(digits)) {
        digits[count++] = (char)('0' + (value % 10ULL));
        value /= 10ULL;
    }
    while (count > 0U) {
        uart16550_putc(COM1_BASE_PORT, digits[--count]);
    }
}

static void uart_put_hex64(uint64_t value) {
    static const char hex_digits[] = "0123456789abcdef";
    unsigned int shift = 60U;
    for (;;) {
        uart16550_putc(COM1_BASE_PORT, hex_digits[(value >> shift) & 0xFULL]);
        if (shift == 0U) {
            break;
        }
        shift -= 4U;
    }
}

static const char *variant_text(const char *text) {
    return text != 0 ? text : "unknown";
}

static void uart_print_variant(void) {
    uart16550_puts(COM1_BASE_PORT, "Architecture ");
    uart16550_puts(COM1_BASE_PORT, variant_text(variant_name()));
    uart16550_puts(COM1_BASE_PORT, "\n");
    uart16550_puts(COM1_BASE_PORT, "Label ");
    uart16550_puts(COM1_BASE_PORT, variant_text(variant_label()));
    uart16550_puts(COM1_BASE_PORT, "\n");
    uart16550_puts(COM1_BASE_PORT, "Profile ");
    uart16550_puts(COM1_BASE_PORT, variant_text(variant_profile()));
    uart16550_puts(COM1_BASE_PORT, "\n");
    uart16550_puts(COM1_BASE_PORT, "Width ");
    uart_put_dec(variant_width_bits());
    uart16550_puts(COM1_BASE_PORT, "\n");
    uart16550_puts(COM1_BASE_PORT, "Word ");
    uart_put_dec(variant_word_bits());
    uart16550_puts(COM1_BASE_PORT, "\n");
    uart16550_puts(COM1_BASE_PORT, "Address ");
    uart_put_dec(variant_addr_bits());
    uart16550_puts(COM1_BASE_PORT, "\n");
    uart16550_puts(COM1_BASE_PORT, "Link ");
    uart_put_dec(variant_link_width());
    uart16550_puts(COM1_BASE_PORT, "\n");
    uart16550_puts(COM1_BASE_PORT, "Base ");
    uart_put_hex64(variant_kernel_base());
    uart16550_puts(COM1_BASE_PORT, "\n");
}

static void console_print_variant(void) {
    console_puts("Architecture: ");
    console_puts(variant_text(variant_name()));
    console_puts("\n");
    console_puts("Label: ");
    console_puts(variant_text(variant_label()));
    console_puts("\n");
    console_puts("Profile: ");
    console_puts(variant_text(variant_profile()));
    console_puts("\n");
    console_puts("Width: ");
    console_put_dec(variant_width_bits());
    console_puts("\n");
    console_puts("Word: ");
    console_put_dec(variant_word_bits());
    console_puts("\n");
    console_puts("Address: ");
    console_put_dec(variant_addr_bits());
    console_puts("\n");
    console_puts("Link: ");
    console_put_dec(variant_link_width());
    console_puts("\n");
    console_puts("Base: ");
    console_put_hex64(variant_kernel_base());
    console_puts("\n");
}

void kmain(void) {
    arch_x86_64_simd_enable();
    uart16550_init(COM1_BASE_PORT);
    uart16550_puts(COM1_BASE_PORT, "Kernel initialized.\n");
    variant_boot_init();
    (void)variant_self_check_ok();
    (void)kernel64_profile_ready();
    uart_print_variant();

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
    console_set_framebuffer_output(0);
    uart16550_puts(COM1_BASE_PORT, "Console font initialized.\n");
    console_print_variant();

    smp_init();
    uart16550_puts(COM1_BASE_PORT, "SMP initialized.\n");

    sched_init();
    process_init();
    job_init();
    uart16550_puts(COM1_BASE_PORT, "Scheduler initialized.\n");

    syscall_init();
    uart16550_puts(COM1_BASE_PORT, "Syscall ABI initialized.\n");

    block_queue_init();
    uart16550_puts(COM1_BASE_PORT, "Block queue initialized.\n");

    dma_init();
    audit_init();
    ipc_init();
    syncprim_init();
    devreg_init();
    coreinv_init();
    textmetric_init();
    console_refresh_display();
    condiag_init();
    termout_init();
    termlog_init();
    termsess_init();
    termhelp_init();
    uart16550_puts(COM1_BASE_PORT, "DMA, audit, IPC, sync, device registry, core invariants, console diagnostics, text metrics, and terminal output initialized.\n");

    mem_init();
    uart16550_puts(COM1_BASE_PORT, "Memory pools initialized.\n");

    pci_init();
    uart16550_puts(COM1_BASE_PORT, "PCI bus scanned.\n");

    bus_diag_init();
    bus_diag_refresh();
    rtc_init();
    klog_init();
    (void)klog_write(KLOG_LEVEL_INFO, 1U, "boot");
    (void)termlog_write(TERMLOG_INFO, 1U, "boot", "kmain");
    termdiag_init();
    uart16550_puts(COM1_BASE_PORT, "Bus, RTC, and kernel log diagnostics initialized.\n");

    gpu_init();
    gui_init();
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
    rtc_set_base(pit_get_ticks(), pit_get_frequency());
    ps2_keyboard_set_callback(shell_handle_char);
    ps2_keyboard_set_hot_callback(gui_desktop_scancode);
    ps2_keyboard_init();
    ps2_mouse_init();
    cpu_enable_interrupts();
    console_puts("PIT and interrupts enabled.\n");

    if (gpu_fb_ready()) {
        (void)gui_desktop_start();
    } else {
        console_set_framebuffer_output(1);
    }

    shell_init();

    for (;;) {
        ps2_mouse_drain();
        if (gui_desktop_active()) {
            int32_t mx = ps2_mouse_x();
            int32_t my = ps2_mouse_y();
            uint8_t mb = ps2_mouse_buttons();
            static int32_t last_mx = 0;
            static int32_t last_my = 0;
            static uint8_t last_mb = 0U;
            if (mx != last_mx || my != last_my || mb != last_mb) {
                gui_desktop_input_mouse(mx, my, mb);
                last_mx = mx;
                last_my = my;
                last_mb = mb;
            }
            gui_desktop_tick();
        }
        ps2_keyboard_drain();
        {
            char c;
            while (uart16550_try_getc(COM1_BASE_PORT, &c)) {
                shell_handle_char(c);
            }
        }
        cpu_halt();
    }
}
