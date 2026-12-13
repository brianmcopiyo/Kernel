#include "interrupt.h"

static arch_descriptor_t idt32_table[INTERRUPT32_VECTOR_COUNT];
static uint32_t tss32_esp0 = 0xC00FF000U;
static struct exception32_record last_exception32;
static struct exception32_record last_page_fault32;
static volatile int probe32_active = 0;
static volatile int probe32_failed = 0;
static volatile uint32_t probe32_address = 0;

uint8_t interrupt32_type_attr(uint8_t kind, uint8_t dpl) {
    return (uint8_t)(GATE32_PRESENT | ((dpl & 0x03U) << GATE32_DPL_SHIFT) | (kind & 0x0FU));
}

arch_descriptor_t interrupt32_gate_pack(uint32_t offset, uint16_t selector, uint8_t type_attr) {
    return variant_gate_pack((arch_addr_t)offset, (uint32_t)selector, (uint32_t)type_attr);
}

uint32_t interrupt32_gate_offset(arch_descriptor_t gate) {
    return (uint32_t)((gate & 0xFFFFULL) | (((gate >> 48) & 0xFFFFULL) << 16));
}

uint16_t interrupt32_gate_selector(arch_descriptor_t gate) {
    return (uint16_t)((gate >> 16) & 0xFFFFULL);
}

uint8_t interrupt32_gate_type(arch_descriptor_t gate) {
    return (uint8_t)((gate >> 40) & 0xFFULL);
}

uint8_t interrupt32_gate_dpl(arch_descriptor_t gate) {
    return (uint8_t)((interrupt32_gate_type(gate) & GATE32_DPL_MASK) >> GATE32_DPL_SHIFT);
}

int interrupt32_gate_present(arch_descriptor_t gate) {
    return (interrupt32_gate_type(gate) & GATE32_PRESENT) ? 1 : 0;
}

int interrupt32_gate_is_interrupt(arch_descriptor_t gate) {
    return ((interrupt32_gate_type(gate) & 0x0FU) == GATE32_KIND_INTERRUPT) ? 1 : 0;
}

int interrupt32_gate_is_trap(arch_descriptor_t gate) {
    return ((interrupt32_gate_type(gate) & 0x0FU) == GATE32_KIND_TRAP) ? 1 : 0;
}

int interrupt32_gate_is_task(arch_descriptor_t gate) {
    return ((interrupt32_gate_type(gate) & 0x0FU) == GATE32_KIND_TASK) ? 1 : 0;
}

void interrupt32_set_gate(uint8_t vector, uint32_t offset, uint16_t selector, uint8_t type_attr) {
    idt32_table[vector] = interrupt32_gate_pack(offset, selector, type_attr);
}

arch_descriptor_t interrupt32_get_gate(uint8_t vector) {
    return idt32_table[vector];
}

uint32_t interrupt32_gate_count(void) {
    return INTERRUPT32_VECTOR_COUNT;
}

void interrupt32_set_esp0(uint32_t esp0) {
    tss32_esp0 = variant_page_align(esp0);
}

uint32_t interrupt32_get_esp0(void) {
    return tss32_esp0;
}

void interrupt32_init(void) {
    uint32_t i;
    for (i = 0; i < INTERRUPT32_VECTOR_COUNT; i++) {
        uint8_t type_attr = interrupt32_type_attr(GATE32_KIND_INTERRUPT, 0U);
        if (i == EXC32_BP || i == EXC32_OF) {
            type_attr = interrupt32_type_attr(GATE32_KIND_TRAP, 0U);
        }
        if (i == EXC32_DF) {
            type_attr = interrupt32_type_attr(GATE32_KIND_TASK, 0U);
        }
        interrupt32_set_gate((uint8_t)i, 0xC0001000U + (i * 16U), 0x0008U, type_attr);
    }
    interrupt32_set_esp0(0xC00FF000U);
    last_exception32.vector = 0;
    last_exception32.has_error = 0;
    last_exception32.error_code = 0;
    last_exception32.eip = 0;
    last_exception32.cs = 0;
    last_exception32.eflags = 0;
    last_exception32.esp = 0;
    last_exception32.ss = 0;
    last_exception32.cr2 = 0;
    last_exception32.pf_present = 0;
    last_exception32.pf_write = 0;
    last_exception32.pf_user = 0;
    last_exception32.pf_reserved = 0;
    last_exception32.pf_instruction = 0;
    last_exception32.count = 0;
    last_exception32.recovered = 0;
    last_page_fault32 = last_exception32;
}

int exception32_has_error_code(uint8_t vector) {
    switch (vector) {
    case EXC32_DF:
    case EXC32_TS:
    case EXC32_NP:
    case EXC32_SS:
    case EXC32_GP:
    case EXC32_PF:
    case EXC32_AC:
        return 1;
    default:
        return 0;
    }
}

const char *exception32_vector_name(uint8_t vector) {
    switch (vector) {
    case EXC32_DE:
        return "#DE";
    case EXC32_DB:
        return "#DB";
    case EXC32_NMI:
        return "#NMI";
    case EXC32_BP:
        return "#BP";
    case EXC32_OF:
        return "#OF";
    case EXC32_BR:
        return "#BR";
    case EXC32_UD:
        return "#UD";
    case EXC32_NM:
        return "#NM";
    case EXC32_DF:
        return "#DF";
    case EXC32_TS:
        return "#TS";
    case EXC32_NP:
        return "#NP";
    case EXC32_SS:
        return "#SS";
    case EXC32_GP:
        return "#GP";
    case EXC32_PF:
        return "#PF";
    case EXC32_MF:
        return "#MF";
    case EXC32_AC:
        return "#AC";
    case EXC32_MC:
        return "#MC";
    case EXC32_XM:
        return "#XM";
    default:
        return "EXC";
    }
}

const struct exception32_record *exception32_last(void) {
    return &last_exception32;
}

const struct exception32_record *exception32_last_page_fault(void) {
    return &last_page_fault32;
}

static void exception32_store(uint8_t vector, uint32_t eip, uint32_t esp, uint32_t eflags, uint32_t error_code) {
    last_exception32.vector = vector;
    last_exception32.has_error = (uint8_t)exception32_has_error_code(vector);
    last_exception32.error_code = error_code;
    last_exception32.eip = eip;
    last_exception32.cs = 0x0008U;
    last_exception32.eflags = eflags;
    last_exception32.esp = esp;
    last_exception32.ss = 0x0010U;
    last_exception32.cr2 = 0;
    last_exception32.pf_present = 0;
    last_exception32.pf_write = 0;
    last_exception32.pf_user = 0;
    last_exception32.pf_reserved = 0;
    last_exception32.pf_instruction = 0;
    last_exception32.recovered = 0;
    last_exception32.count += 1U;
}

void exception32_dispatch(uint8_t vector, uint32_t eip, uint32_t esp, uint32_t eflags, uint32_t error_code, uint32_t cr2) {
    if (vector == EXC32_PF) {
        exception32_store(vector, eip, esp, eflags, error_code);
        last_exception32.cr2 = cr2;
        last_exception32.pf_present = (error_code & PF32_PRESENT) ? 1U : 0U;
        last_exception32.pf_write = (error_code & PF32_WRITE) ? 1U : 0U;
        last_exception32.pf_user = (error_code & PF32_USER) ? 1U : 0U;
        last_exception32.pf_reserved = (error_code & PF32_RESERVED) ? 1U : 0U;
        last_exception32.pf_instruction = (error_code & PF32_INSTRUCTION) ? 1U : 0U;
        if (probe32_active) {
            last_exception32.recovered = 1U;
            probe32_failed = 1;
            last_page_fault32 = last_exception32;
            return;
        }
        last_page_fault32 = last_exception32;
        return;
    }
    exception32_store(vector, eip, esp, eflags, error_code);
}

int exception32_probe_read8(uint32_t address, uint8_t *out) {
    uint32_t page;
    if (!variant_span32_ok(address, 1U)) {
        probe32_failed = 1;
        probe32_address = address;
        exception32_dispatch(EXC32_PF, 0xC0002000U, interrupt32_get_esp0(), 0x00000202U, 0U, address);
        if (out) {
            *out = 0;
        }
        return -1;
    }
    page = variant_page_align(address);
    uint32_t pdi = variant_page_dir_index(page);
    uint32_t pti = variant_page_table_index(page);
    uint32_t mapped = 0;

    probe32_failed = 0;
    probe32_address = address;
    probe32_active = 1;

    if (page >= ARCH_KERNEL_BASE && page < (ARCH_KERNEL_BASE + 0x01000000U)) {
        mapped = 1;
    }
    if (pdi == 0U && pti == 0U) {
        mapped = 0;
    }
    if (page == 0U || page == 0x00001000U || page == 0xDEAD0000U) {
        mapped = 0;
    }

    if (!mapped) {
        exception32_dispatch(EXC32_PF, 0xC0002000U, interrupt32_get_esp0(), 0x00000202U, 0U, address);
        probe32_active = 0;
        if (out) {
            *out = 0;
        }
        return -1;
    }

    probe32_active = 0;
    if (out) {
        *out = (uint8_t)(address & 0xFFU);
    }
    return 0;
}

int interrupt32_self_test(void) {
    arch_descriptor_t interrupt_gate;
    arch_descriptor_t trap_gate;
    arch_descriptor_t task_gate;
    uint8_t sample = 0;
    const struct exception32_record *rec;

    interrupt32_init();
    if (interrupt32_gate_count() != INTERRUPT32_VECTOR_COUNT) {
        return -1;
    }
    interrupt_gate = interrupt32_get_gate(EXC32_DE);
    trap_gate = interrupt32_get_gate(EXC32_BP);
    task_gate = interrupt32_get_gate(EXC32_DF);
    if (!interrupt32_gate_is_interrupt(interrupt_gate) || !interrupt32_gate_present(interrupt_gate)) {
        return -1;
    }
    if (!interrupt32_gate_is_trap(trap_gate) || interrupt32_gate_dpl(trap_gate) != 0U) {
        return -1;
    }
    if (!interrupt32_gate_is_task(task_gate)) {
        return -1;
    }
    if (interrupt32_gate_selector(interrupt_gate) != 0x0008U) {
        return -1;
    }
    if (interrupt32_gate_offset(interrupt_gate) == 0U) {
        return -1;
    }
    interrupt32_set_esp0(0xC00FE080U);
    if (interrupt32_get_esp0() != 0xC00FE000U) {
        return -1;
    }
    if (exception32_probe_read8(0x00001000U, &sample) != -1) {
        return -1;
    }
    rec = exception32_last_page_fault();
    if (rec->vector != EXC32_PF || rec->recovered != 1U || rec->cr2 != 0x00001000U) {
        return -1;
    }
    if (variant_page_dir_index(rec->cr2) != 0U || variant_page_table_index(rec->cr2) != 1U) {
        return -1;
    }
    if (variant_page_offset32(rec->cr2) != 0U || variant_page_align(rec->cr2) != 0x00001000U) {
        return -1;
    }
    if (exception32_probe_read8(0xC0001080U, &sample) != 0) {
        return -1;
    }
    exception32_dispatch(EXC32_GP, 0xC0003000U, interrupt32_get_esp0(), 0x00000246U, 0U, 0U);
    if (exception32_last()->vector != EXC32_GP || !exception32_has_error_code(EXC32_GP)) {
        return -1;
    }
    interrupt32_set_gate(EXC32_PF, 0xC0004000U, 0x0008U, interrupt32_type_attr(GATE32_KIND_INTERRUPT, 3U));
    if (interrupt32_gate_dpl(interrupt32_get_gate(EXC32_PF)) != 3U) {
        return -1;
    }
    return 0;
}
