#include "exception.h"
#include "cpu.h"
#include "../../drivers/serial/uart16550.h"

static struct exception_record last_exception;
static struct exception_record last_page_fault;
static volatile int probe_active = 0;
static volatile int probe_failed = 0;
static volatile uint64_t probe_resume_rip = 0;

int __attribute__((no_caller_saved_registers)) exception_has_error_code(uint8_t vector) {
    switch (vector) {
    case EXC_DF:
    case EXC_TS:
    case EXC_NP:
    case EXC_SS:
    case EXC_GP:
    case EXC_PF:
    case EXC_AC:
    case EXC_CP:
        return 1;
    default:
        return 0;
    }
}

const char *__attribute__((no_caller_saved_registers)) exception_vector_name(uint8_t vector) {
    switch (vector) {
    case EXC_DE:
        return "#DE";
    case EXC_DB:
        return "#DB";
    case EXC_NMI:
        return "#NMI";
    case EXC_BP:
        return "#BP";
    case EXC_OF:
        return "#OF";
    case EXC_BR:
        return "#BR";
    case EXC_UD:
        return "#UD";
    case EXC_NM:
        return "#NM";
    case EXC_DF:
        return "#DF";
    case EXC_TS:
        return "#TS";
    case EXC_NP:
        return "#NP";
    case EXC_SS:
        return "#SS";
    case EXC_GP:
        return "#GP";
    case EXC_PF:
        return "#PF";
    case EXC_MF:
        return "#MF";
    case EXC_AC:
        return "#AC";
    case EXC_MC:
        return "#MC";
    case EXC_XM:
        return "#XM";
    case EXC_VE:
        return "#VE";
    case EXC_CP:
        return "#CP";
    default:
        return "EXC";
    }
}

const struct exception_record *exception_last(void) {
    return &last_exception;
}

const struct exception_record *exception_last_page_fault(void) {
    return &last_page_fault;
}

static void __attribute__((no_caller_saved_registers)) exception_store(uint8_t vector, struct interrupt_frame *frame, uint64_t error_code) {
    last_exception.vector = vector;
    last_exception.has_error = (uint8_t)exception_has_error_code(vector);
    last_exception.error_code = error_code;
    last_exception.rip = frame->rip;
    last_exception.cs = frame->cs;
    last_exception.rflags = frame->rflags;
    last_exception.rsp = frame->rsp;
    last_exception.ss = frame->ss;
    last_exception.cr2 = 0;
    last_exception.pf_present = 0;
    last_exception.pf_write = 0;
    last_exception.pf_user = 0;
    last_exception.pf_reserved = 0;
    last_exception.pf_instruction = 0;
    last_exception.pf_protection_key = 0;
    last_exception.recovered = 0;
    last_exception.count += 1U;
}

static void __attribute__((no_caller_saved_registers)) exception_store_page_fault(struct interrupt_frame *frame, uint64_t error_code, uint64_t cr2) {
    exception_store(EXC_PF, frame, error_code);
    last_exception.cr2 = cr2;
    last_exception.pf_present = (error_code & PF_PRESENT) ? 1U : 0U;
    last_exception.pf_write = (error_code & PF_WRITE) ? 1U : 0U;
    last_exception.pf_user = (error_code & PF_USER) ? 1U : 0U;
    last_exception.pf_reserved = (error_code & PF_RESERVED) ? 1U : 0U;
    last_exception.pf_instruction = (error_code & PF_INSTRUCTION) ? 1U : 0U;
    last_exception.pf_protection_key = (error_code & PF_PROTECTION_KEY) ? 1U : 0U;
    last_page_fault = last_exception;
}

static void __attribute__((no_caller_saved_registers)) exception_report(uint8_t vector, uint64_t error_code, uint64_t cr2) {
    uart16550_puts(COM1_BASE_PORT, "Exception ");
    uart16550_puts(COM1_BASE_PORT, exception_vector_name(vector));
    uart16550_puts(COM1_BASE_PORT, " err=");
    {
        char digits[20];
        int n = 0;
        uint64_t value = error_code;
        if (value == 0ULL) {
            uart16550_putc(COM1_BASE_PORT, '0');
        } else {
            while (value > 0ULL && n < 19) {
                digits[n++] = (char)('0' + (value % 10ULL));
                value /= 10ULL;
            }
            while (n > 0) {
                uart16550_putc(COM1_BASE_PORT, digits[--n]);
            }
        }
    }
    if (vector == EXC_PF) {
        uart16550_puts(COM1_BASE_PORT, " cr2=");
        {
            static const char hex[] = "0123456789abcdef";
            unsigned int shift = 60U;
            for (;;) {
                uart16550_putc(COM1_BASE_PORT, hex[(cr2 >> shift) & 0xFULL]);
                if (shift == 0U) {
                    break;
                }
                shift -= 4U;
            }
        }
    }
    uart16550_puts(COM1_BASE_PORT, "\n");
}

void __attribute__((no_caller_saved_registers)) exception_dispatch(uint8_t vector, struct interrupt_frame *frame, uint64_t error_code) {
    uint64_t cr2 = 0;
    if (vector == EXC_PF) {
        cr2 = cpu_read_cr2();
        exception_store_page_fault(frame, error_code, cr2);
        if (probe_active) {
            probe_failed = 1;
            last_exception.recovered = 1U;
            last_page_fault.recovered = 1U;
            frame->rip = probe_resume_rip;
            return;
        }
        exception_report(vector, error_code, cr2);
        cpu_halt_forever();
        return;
    }

    exception_store(vector, frame, error_code);
    if (vector == EXC_BP || vector == EXC_DB || vector == EXC_OF) {
        return;
    }
    exception_report(vector, error_code, 0);
    cpu_halt_forever();
}

int exception_probe_read8(uint64_t address, uint8_t *out) {
    uint8_t value = 0;
    probe_failed = 0;
    probe_active = 1;
    __asm__ volatile(
        "leaq 1f(%%rip), %%rax\n\t"
        "movq %%rax, %1\n\t"
        "movb (%2), %%al\n\t"
        "1:\n\t"
        "movb %%al, %0\n\t"
        : "=m"(value), "=m"(probe_resume_rip)
        : "r"(address)
        : "rax", "memory");
    probe_active = 0;
    if (probe_failed) {
        return -1;
    }
    if (out) {
        *out = value;
    }
    return 0;
}
