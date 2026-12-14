#include "syscall.h"
#include "../arch/x86_64/gdt.h"
#include "../arch/x86_64/tss.h"
#include "../mm/vmm.h"
#include "../arch/variant.h"
#include "gui/kernel_api.h"

static struct syscall_state syscall_current;
static uint8_t syscall_kernel_stack[4096] __attribute__((aligned(16)));

static uint64_t syscall_read_msr(uint32_t msr) {
    uint32_t low = 0;
    uint32_t high = 0;
    __asm__ volatile ("rdmsr" : "=a"(low), "=d"(high) : "c"(msr));
    return ((uint64_t)high << 32) | (uint64_t)low;
}

static void syscall_write_msr(uint32_t msr, uint64_t value) {
    uint32_t low = (uint32_t)(value & 0xFFFFFFFFULL);
    uint32_t high = (uint32_t)(value >> 32);
    __asm__ volatile ("wrmsr" : : "c"(msr), "a"(low), "d"(high) : "memory");
}

void syscall_entry_stub(void) {
}

void syscall_init(void) {
    struct tss64 *tss = tss_get();
    uint64_t entry = (uint64_t)(uintptr_t)&syscall_entry_stub;
    uint64_t star;
    uint64_t efer;
    uint16_t user_star_cs = (uint16_t)(GDT_USER_CODE_SELECTOR & 0xFFF8U);

    syscall_current.ring = SYSCALL_RING0;
    syscall_current.kernel_cs = GDT_KERNEL_CODE_SELECTOR;
    syscall_current.kernel_ss = GDT_KERNEL_DATA_SELECTOR;
    syscall_current.user_cs = GDT_USER_CODE_SELECTOR;
    syscall_current.user_ds = GDT_USER_DATA_SELECTOR;
    syscall_current.rsp0 = (uint64_t)(uintptr_t)&syscall_kernel_stack[sizeof(syscall_kernel_stack)];
    if (tss != 0) {
        tss->rsp0 = syscall_current.rsp0;
    }
    star = ((uint64_t)user_star_cs << 48) | ((uint64_t)GDT_KERNEL_CODE_SELECTOR << 32);
    syscall_current.star = star;
    syscall_current.lstar = entry;
    syscall_current.fmask = 0x257FD5ULL;
    efer = syscall_read_msr((uint32_t)IA32_EFER);
    efer |= IA32_EFER_SCE;
    syscall_write_msr((uint32_t)IA32_EFER, efer);
    syscall_write_msr((uint32_t)IA32_STAR, star);
    syscall_write_msr((uint32_t)IA32_LSTAR, entry);
    syscall_write_msr((uint32_t)IA32_FMASK, syscall_current.fmask);
    syscall_current.efer = syscall_read_msr((uint32_t)IA32_EFER);
    syscall_current.last_number = 0;
    syscall_current.last_arg0 = 0;
    syscall_current.last_arg1 = 0;
    syscall_current.last_status = SYSCALL_OK;
    syscall_current.call_count = 0;
}

uint32_t syscall_ring(void) {
    return syscall_current.ring;
}

void syscall_enter_user(void) {
    syscall_current.ring = SYSCALL_RING3;
}

void syscall_enter_kernel(void) {
    syscall_current.ring = SYSCALL_RING0;
}

int syscall_is_user(void) {
    return (syscall_current.ring == SYSCALL_RING3) ? 1 : 0;
}

uint16_t syscall_user_code_selector(void) {
    return syscall_current.user_cs;
}

uint16_t syscall_user_data_selector(void) {
    return syscall_current.user_ds;
}

uint64_t syscall_get_rsp0(void) {
    return syscall_current.rsp0;
}

void syscall_set_rsp0(uint64_t rsp0) {
    struct tss64 *tss;
    if (rsp0 < 16ULL || (rsp0 & 0xFULL) != 0ULL || !variant_higher_half_ok(rsp0 - 16ULL)) {
        return;
    }
    tss = tss_get();
    syscall_current.rsp0 = rsp0;
    if (tss != 0) {
        tss->rsp0 = rsp0;
    }
}

uint64_t syscall_get_star(void) {
    return syscall_current.star;
}

uint64_t syscall_get_lstar(void) {
    return syscall_current.lstar;
}

uint64_t syscall_get_fmask(void) {
    return syscall_current.fmask;
}

int syscall_user_pointer_ok(uint64_t address, uint64_t length) {
    if (length == 0ULL || address == 0ULL) {
        return 0;
    }
    if (!variant_canonical_addr_ok(address)) {
        return 0;
    }
    if (address + length < address) {
        return 0;
    }
    if (!variant_canonical_addr_ok(address + length - 1ULL)) {
        return 0;
    }
    if (variant_higher_half_ok(address)) {
        return syscall_is_user() ? 0 : 1;
    }
    if (syscall_is_user() && address >= 0x0000800000000000ULL) {
        return 0;
    }
    (void)vmm_page_mapped;
    return 1;
}

uint64_t syscall_dispatch(uint64_t number, uint64_t arg0, uint64_t arg1, uint64_t arg2, uint64_t arg3, uint64_t arg4, uint64_t arg5) {
    uint64_t status = SYSCALL_OK;
    (void)arg2;
    (void)arg3;
    (void)arg4;
    (void)arg5;
    syscall_current.last_number = number;
    syscall_current.last_arg0 = arg0;
    syscall_current.last_arg1 = arg1;
    syscall_current.call_count = syscall_current.call_count + 1ULL;
    switch (number) {
    case SYSCALL_NR_NOP:
        status = SYSCALL_OK;
        break;
    case SYSCALL_NR_GETRING:
        status = syscall_current.ring;
        break;
    case SYSCALL_NR_WRITE:
        if (!syscall_user_pointer_ok(arg0, arg1 == 0ULL ? 1ULL : arg1)) {
            status = SYSCALL_ERR_BADPTR;
        } else {
            status = arg1;
        }
        break;
    case SYSCALL_NR_READ:
        if (!syscall_user_pointer_ok(arg0, arg1 == 0ULL ? 1ULL : arg1)) {
            status = SYSCALL_ERR_BADPTR;
        } else {
            status = arg1;
        }
        break;
    case SYSCALL_NR_YIELD:
        status = SYSCALL_OK;
        break;
    case SYSCALL_NR_PTRCHECK:
        status = syscall_user_pointer_ok(arg0, arg1 == 0ULL ? 1ULL : arg1) ? SYSCALL_OK : SYSCALL_ERR_BADPTR;
        break;
    case SYSCALL_NR_EVENT:
        status = (uint64_t)gui_syscall_event(arg0, arg1, arg2, arg3);
        break;
    case SYSCALL_NR_SURFACE:
        status = (uint64_t)gui_syscall_surface(arg0, arg1, arg2, arg3, arg4, arg5);
        break;
    default:
        status = SYSCALL_ERR_BADNUM;
        break;
    }
    syscall_current.last_status = status;
    return status;
}

const struct syscall_state *syscall_get_state(void) {
    return &syscall_current;
}

int syscall_self_test(void) {
    const struct syscall_state *state;
    syscall_init();
    state = syscall_get_state();
    if ((state->efer & IA32_EFER_SCE) == 0ULL) {
        return -1;
    }
    if (syscall_get_star() != state->star || syscall_get_lstar() == 0ULL) {
        return -1;
    }
    if (syscall_user_code_selector() != GDT_USER_CODE_SELECTOR) {
        return -1;
    }
    syscall_enter_user();
    if (!syscall_is_user()) {
        return -1;
    }
    if (syscall_user_pointer_ok(0xffffffff80000000ULL, 8ULL)) {
        return -1;
    }
    if (syscall_dispatch(SYSCALL_NR_PTRCHECK, 0xffffffff80000000ULL, 8ULL, 0, 0, 0, 0) !=
        SYSCALL_ERR_BADPTR) {
        return -1;
    }
    if (syscall_dispatch(SYSCALL_NR_GETRING, 0, 0, 0, 0, 0, 0) != SYSCALL_RING3) {
        return -1;
    }
    syscall_enter_kernel();
    if (syscall_dispatch(SYSCALL_NR_NOP, 0, 0, 0, 0, 0, 0) != SYSCALL_OK) {
        return -1;
    }
    return 0;
}
