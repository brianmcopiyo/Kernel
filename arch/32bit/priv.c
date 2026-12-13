#include "priv.h"
#include "interrupt.h"

static struct priv32_state priv32_current;
static uint32_t priv32_last_nr = 0;
static uint32_t priv32_last_st = PRIV32_STATUS_OK;
static uint32_t priv32_calls = 0;

void priv32_init(void) {
    priv32_current.ring = PRIV32_RING0;
    priv32_current.cs = PRIV32_KERNEL_CODE_SEL;
    priv32_current.ds = PRIV32_KERNEL_DATA_SEL;
    priv32_current.esp0 = interrupt32_get_esp0();
    if (priv32_current.esp0 == 0U) {
        priv32_current.esp0 = 0xC00FF000U;
    }
    priv32_current.user_esp = 0xBFFFF000U;
    priv32_current.eip = 0xC0001000U;
    priv32_current.sysenter_cs = PRIV32_KERNEL_CODE_SEL;
    priv32_current.sysenter_esp = priv32_current.esp0;
    priv32_current.sysenter_eip = 0xC0008000U;
    priv32_last_nr = 0;
    priv32_last_st = PRIV32_STATUS_OK;
    priv32_calls = 0;
    interrupt32_set_esp0(priv32_current.esp0);
    interrupt32_set_gate(PRIV32_SYSCALL_VECTOR, priv32_current.sysenter_eip, PRIV32_KERNEL_CODE_SEL,
                         interrupt32_type_attr(GATE32_KIND_INTERRUPT, 3U));
}

uint8_t priv32_ring(void) {
    return priv32_current.ring;
}

void priv32_enter_user(void) {
    priv32_current.ring = PRIV32_RING3;
    priv32_current.cs = PRIV32_USER_CODE_SEL;
    priv32_current.ds = PRIV32_USER_DATA_SEL;
    interrupt32_set_esp0(priv32_current.esp0);
}

void priv32_enter_kernel(void) {
    priv32_current.ring = PRIV32_RING0;
    priv32_current.cs = PRIV32_KERNEL_CODE_SEL;
    priv32_current.ds = PRIV32_KERNEL_DATA_SEL;
}

int priv32_is_user(void) {
    return (priv32_current.ring == PRIV32_RING3) ? 1 : 0;
}

uint16_t priv32_user_code_selector(void) {
    return PRIV32_USER_CODE_SEL;
}

uint16_t priv32_user_data_selector(void) {
    return PRIV32_USER_DATA_SEL;
}

uint8_t priv32_descriptor_dpl(arch_descriptor_t desc) {
    return (uint8_t)(((desc >> 45) & 0x3ULL));
}

arch_descriptor_t priv32_user_code_descriptor(void) {
    return variant_descriptor_pack(0U, 0xFFFFFU, 0xFAU, 0xCU);
}

arch_descriptor_t priv32_user_data_descriptor(void) {
    return variant_descriptor_pack(0U, 0xFFFFFU, 0xF2U, 0xCU);
}

uint32_t priv32_page_flags_user(uint32_t flags) {
    return flags | PRIV32_PAGE_PRESENT | PRIV32_PAGE_USER;
}

int priv32_page_user_allowed(uint32_t flags) {
    return ((flags & PRIV32_PAGE_USER) != 0U) ? 1 : 0;
}

int priv32_address_user_ok(uint32_t address) {
    if (address >= ARCH_KERNEL_BASE) {
        return priv32_is_user() ? 0 : 1;
    }
    return 1;
}

void priv32_set_esp0(uint32_t esp0) {
    priv32_current.esp0 = esp0;
    priv32_current.sysenter_esp = esp0;
    interrupt32_set_esp0(esp0);
}

uint32_t priv32_get_esp0(void) {
    return priv32_current.esp0;
}

uint32_t priv32_syscall(uint32_t number, uint32_t arg0, uint32_t arg1) {
    uint32_t status = PRIV32_STATUS_OK;
    priv32_last_nr = number;
    priv32_calls = priv32_calls + 1U;
    interrupt32_set_esp0(priv32_current.esp0);
    switch (number) {
    case PRIV32_SYSCALL_NOP:
        status = PRIV32_STATUS_OK;
        break;
    case PRIV32_SYSCALL_GETRING:
        status = priv32_current.ring;
        break;
    case PRIV32_SYSCALL_PAGECHECK:
        if (!variant_span32_ok(arg0, 1U)) {
            status = PRIV32_STATUS_BADADDR;
        } else if (!priv32_address_user_ok(arg0)) {
            status = PRIV32_STATUS_DENIED;
        } else if (!priv32_page_user_allowed(arg1) && priv32_is_user()) {
            status = PRIV32_STATUS_DENIED;
        } else {
            status = variant_page_align(arg0);
        }
        break;
    case PRIV32_SYSCALL_ESP0:
        status = priv32_current.esp0;
        break;
    default:
        status = PRIV32_STATUS_BADNUM;
        break;
    }
    priv32_last_st = status;
    return status;
}

uint32_t priv32_last_number(void) {
    return priv32_last_nr;
}

uint32_t priv32_last_status(void) {
    return priv32_last_st;
}

uint32_t priv32_syscall_count(void) {
    return priv32_calls;
}

const struct priv32_state *priv32_state(void) {
    return &priv32_current;
}

int priv32_self_test(void) {
    arch_descriptor_t code;
    arch_descriptor_t data;
    arch_descriptor_t gate;
    priv32_init();
    code = priv32_user_code_descriptor();
    data = priv32_user_data_descriptor();
    if (priv32_descriptor_dpl(code) != 3U || priv32_descriptor_dpl(data) != 3U) {
        return -1;
    }
    gate = interrupt32_get_gate(PRIV32_SYSCALL_VECTOR);
    if (!interrupt32_gate_present(gate) || interrupt32_gate_dpl(gate) != 3U) {
        return -1;
    }
    priv32_enter_user();
    if (!priv32_is_user() || priv32_address_user_ok(0xC0001000U)) {
        return -1;
    }
    if (priv32_syscall(PRIV32_SYSCALL_PAGECHECK, 0xC0001000U, PRIV32_PAGE_PRESENT) !=
        PRIV32_STATUS_DENIED) {
        return -1;
    }
    if (priv32_syscall(PRIV32_SYSCALL_GETRING, 0U, 0U) != PRIV32_RING3) {
        return -1;
    }
    priv32_enter_kernel();
    if (priv32_syscall(PRIV32_SYSCALL_ESP0, 0U, 0U) != priv32_get_esp0()) {
        return -1;
    }
    return 0;
}
