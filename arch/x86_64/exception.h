#ifndef ARCH_X86_64_EXCEPTION_H
#define ARCH_X86_64_EXCEPTION_H

#include <stdint.h>
#include "idt.h"

#define EXC_DE 0U
#define EXC_DB 1U
#define EXC_NMI 2U
#define EXC_BP 3U
#define EXC_OF 4U
#define EXC_BR 5U
#define EXC_UD 6U
#define EXC_NM 7U
#define EXC_DF 8U
#define EXC_TS 10U
#define EXC_NP 11U
#define EXC_SS 12U
#define EXC_GP 13U
#define EXC_PF 14U
#define EXC_MF 16U
#define EXC_AC 17U
#define EXC_MC 18U
#define EXC_XM 19U
#define EXC_VE 20U
#define EXC_CP 21U

#define PF_PRESENT (1U << 0)
#define PF_WRITE (1U << 1)
#define PF_USER (1U << 2)
#define PF_RESERVED (1U << 3)
#define PF_INSTRUCTION (1U << 4)
#define PF_PROTECTION_KEY (1U << 5)

struct exception_record {
    uint8_t vector;
    uint8_t has_error;
    uint64_t error_code;
    uint64_t rip;
    uint64_t cs;
    uint64_t rflags;
    uint64_t rsp;
    uint64_t ss;
    uint64_t cr2;
    uint32_t pf_present;
    uint32_t pf_write;
    uint32_t pf_user;
    uint32_t pf_reserved;
    uint32_t pf_instruction;
    uint32_t pf_protection_key;
    uint32_t count;
    uint32_t recovered;
};

void exception_dispatch(uint8_t vector, struct interrupt_frame *frame, uint64_t error_code);
int exception_try_probe_recover(struct interrupt_frame *frame, uint64_t error_code);
const struct exception_record *exception_last(void);
const struct exception_record *exception_last_page_fault(void);
const char *exception_vector_name(uint8_t vector);
int exception_probe_read8(uint64_t address, uint8_t *out);
int exception_has_error_code(uint8_t vector);

extern volatile int exception_probe_active;
extern volatile int exception_probe_failed;
extern volatile uint64_t exception_probe_resume_rip;
extern volatile uint64_t exception_probe_address;

#endif
