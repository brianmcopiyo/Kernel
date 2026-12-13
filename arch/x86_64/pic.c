#include "pic.h"
#include "io.h"
#include "../../mm/vmm.h"

#define PIC1_CMD  0x20U
#define PIC1_DATA 0x21U
#define PIC2_CMD  0xA0U
#define PIC2_DATA 0xA1U

#define ICW1_INIT 0x10U
#define ICW1_ICW4 0x01U
#define ICW4_8086 0x01U
#define PIC_EOI   0x20U
#define IA32_APIC_BASE_MSR 0x1BU
#define IA32_APIC_BASE_ENABLE (1ULL << 11)
#define APIC_TPR 0x80U
#define APIC_SVR 0xF0U
#define APIC_LVT_LINT0 0x350U
#define APIC_LVT_LINT1 0x360U
#define APIC_SVR_ENABLE (1U << 8)
#define APIC_LVT_EXTINT 0x700U
#define APIC_LVT_NMI 0x400U

static uint64_t read_msr(uint32_t msr) {
    uint32_t lo;
    uint32_t hi;
    __asm__ volatile ("rdmsr" : "=a"(lo), "=d"(hi) : "c"(msr));
    return ((uint64_t)hi << 32) | lo;
}

static void write_msr(uint32_t msr, uint64_t value) {
    uint32_t lo = (uint32_t)value;
    uint32_t hi = (uint32_t)(value >> 32);
    __asm__ volatile ("wrmsr" : : "c"(msr), "a"(lo), "d"(hi));
}

static void apic_enable_virtual_wire(void) {
    uint64_t apic_base = read_msr(IA32_APIC_BASE_MSR);
    write_msr(IA32_APIC_BASE_MSR, apic_base | IA32_APIC_BASE_ENABLE);
    uint64_t apic_phys = apic_base & 0xFFFFFFFFFFFFF000ULL;
    uint64_t apic_virt = apic_phys + vmm_get_hhdm_offset();
    if (vmm_map_page(vmm_get_kernel_pml4(), apic_virt, apic_phys, PTE_PRESENT | PTE_WRITABLE | PTE_CACHE_DISABLE) != 0) {
        return;
    }

    volatile uint32_t *apic = (volatile uint32_t *)(uintptr_t)apic_virt;
    apic[APIC_TPR / 4U] = 0;
    apic[APIC_SVR / 4U] = (apic[APIC_SVR / 4U] & 0xFFFFFF00U) | APIC_SVR_ENABLE | 0xFFU;
    apic[APIC_LVT_LINT0 / 4U] = APIC_LVT_EXTINT;
    apic[APIC_LVT_LINT1 / 4U] = APIC_LVT_NMI;
}

void pic_init(void) {
    apic_enable_virtual_wire();
    uint8_t mask1 = port_inb(PIC1_DATA);
    uint8_t mask2 = port_inb(PIC2_DATA);
    (void)mask1;
    (void)mask2;

    port_outb(PIC1_CMD, ICW1_INIT | ICW1_ICW4);
    port_outb(PIC2_CMD, ICW1_INIT | ICW1_ICW4);

    port_outb(PIC1_DATA, PIC1_VECTOR_OFFSET);
    port_outb(PIC2_DATA, PIC2_VECTOR_OFFSET);

    port_outb(PIC1_DATA, 0x04U);
    port_outb(PIC2_DATA, 0x02U);

    port_outb(PIC1_DATA, ICW4_8086);
    port_outb(PIC2_DATA, ICW4_8086);

    port_outb(PIC1_DATA, 0xFFU);
    port_outb(PIC2_DATA, 0xFFU);
}

void __attribute__((no_caller_saved_registers)) pic_send_eoi(uint8_t irq) {
    if (irq >= 8U) {
        port_outb(PIC2_CMD, PIC_EOI);
    }
    port_outb(PIC1_CMD, PIC_EOI);
}

void pic_set_mask(uint8_t irq_line) {
    uint16_t port = (irq_line < 8U) ? PIC1_DATA : PIC2_DATA;
    uint8_t shift = (irq_line < 8U) ? irq_line : (uint8_t)(irq_line - 8U);
    uint8_t value = (uint8_t)(port_inb(port) | (1U << shift));
    port_outb(port, value);
}

void pic_clear_mask(uint8_t irq_line) {
    uint16_t port = (irq_line < 8U) ? PIC1_DATA : PIC2_DATA;
    uint8_t shift = (irq_line < 8U) ? irq_line : (uint8_t)(irq_line - 8U);
    uint8_t value = (uint8_t)(port_inb(port) & ~(1U << shift));
    port_outb(port, value);
    if (irq_line >= 8U) {
        uint8_t master = (uint8_t)(port_inb(PIC1_DATA) & ~(1U << 2));
        port_outb(PIC1_DATA, master);
    }
}
