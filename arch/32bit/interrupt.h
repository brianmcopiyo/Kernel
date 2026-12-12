#ifndef ARCH_32BIT_INTERRUPT_H
#define ARCH_32BIT_INTERRUPT_H

#include <stdint.h>
#include "width.h"

#define INTERRUPT32_VECTOR_COUNT 256U
#define GATE32_KIND_TASK 0x05U
#define GATE32_KIND_INTERRUPT 0x0EU
#define GATE32_KIND_TRAP 0x0FU
#define GATE32_TYPE_TASK 0x85U
#define GATE32_TYPE_INTERRUPT 0x8EU
#define GATE32_TYPE_TRAP 0x8FU
#define GATE32_DPL_SHIFT 5U
#define GATE32_DPL_MASK 0x60U
#define GATE32_PRESENT 0x80U

#define EXC32_DE 0U
#define EXC32_DB 1U
#define EXC32_NMI 2U
#define EXC32_BP 3U
#define EXC32_OF 4U
#define EXC32_BR 5U
#define EXC32_UD 6U
#define EXC32_NM 7U
#define EXC32_DF 8U
#define EXC32_TS 10U
#define EXC32_NP 11U
#define EXC32_SS 12U
#define EXC32_GP 13U
#define EXC32_PF 14U
#define EXC32_MF 16U
#define EXC32_AC 17U
#define EXC32_MC 18U
#define EXC32_XM 19U

#define PF32_PRESENT (1U << 0)
#define PF32_WRITE (1U << 1)
#define PF32_USER (1U << 2)
#define PF32_RESERVED (1U << 3)
#define PF32_INSTRUCTION (1U << 4)

struct exception32_record {
    uint8_t vector;
    uint8_t has_error;
    uint32_t error_code;
    uint32_t eip;
    uint32_t cs;
    uint32_t eflags;
    uint32_t esp;
    uint32_t ss;
    uint32_t cr2;
    uint32_t pf_present;
    uint32_t pf_write;
    uint32_t pf_user;
    uint32_t pf_reserved;
    uint32_t pf_instruction;
    uint32_t count;
    uint32_t recovered;
};

void interrupt32_init(void);
void interrupt32_set_esp0(uint32_t esp0);
uint32_t interrupt32_get_esp0(void);
uint8_t interrupt32_type_attr(uint8_t kind, uint8_t dpl);
arch_descriptor_t interrupt32_gate_pack(uint32_t offset, uint16_t selector, uint8_t type_attr);
void interrupt32_set_gate(uint8_t vector, uint32_t offset, uint16_t selector, uint8_t type_attr);
arch_descriptor_t interrupt32_get_gate(uint8_t vector);
uint32_t interrupt32_gate_offset(arch_descriptor_t gate);
uint16_t interrupt32_gate_selector(arch_descriptor_t gate);
uint8_t interrupt32_gate_type(arch_descriptor_t gate);
uint8_t interrupt32_gate_dpl(arch_descriptor_t gate);
int interrupt32_gate_present(arch_descriptor_t gate);
uint32_t interrupt32_gate_count(void);
int interrupt32_gate_is_interrupt(arch_descriptor_t gate);
int interrupt32_gate_is_trap(arch_descriptor_t gate);
int interrupt32_gate_is_task(arch_descriptor_t gate);
int interrupt32_self_test(void);

void exception32_dispatch(uint8_t vector, uint32_t eip, uint32_t esp, uint32_t eflags, uint32_t error_code, uint32_t cr2);
const struct exception32_record *exception32_last(void);
const struct exception32_record *exception32_last_page_fault(void);
const char *exception32_vector_name(uint8_t vector);
int exception32_has_error_code(uint8_t vector);
int exception32_probe_read8(uint32_t address, uint8_t *out);

#endif
