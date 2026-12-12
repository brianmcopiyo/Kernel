#ifndef ARCH_32BIT_PRIV_H
#define ARCH_32BIT_PRIV_H

#include <stdint.h>
#include "width.h"

#define PRIV32_RING0 0U
#define PRIV32_RING3 3U

#define PRIV32_KERNEL_CODE_SEL 0x08U
#define PRIV32_KERNEL_DATA_SEL 0x10U
#define PRIV32_USER_CODE_SEL 0x1BU
#define PRIV32_USER_DATA_SEL 0x23U

#define PRIV32_PAGE_PRESENT 0x001U
#define PRIV32_PAGE_WRITE 0x002U
#define PRIV32_PAGE_USER 0x004U

#define PRIV32_SYSCALL_VECTOR 0x80U
#define PRIV32_SYSENTER_CS_MSR 0x174U
#define PRIV32_SYSENTER_ESP_MSR 0x175U
#define PRIV32_SYSENTER_EIP_MSR 0x176U

#define PRIV32_SYSCALL_NOP 0U
#define PRIV32_SYSCALL_GETRING 1U
#define PRIV32_SYSCALL_PAGECHECK 2U
#define PRIV32_SYSCALL_ESP0 3U

#define PRIV32_STATUS_OK 0U
#define PRIV32_STATUS_DENIED 1U
#define PRIV32_STATUS_BADNUM 2U
#define PRIV32_STATUS_BADADDR 3U

struct priv32_state {
    uint8_t ring;
    uint16_t cs;
    uint16_t ds;
    uint32_t esp0;
    uint32_t user_esp;
    uint32_t eip;
    uint32_t sysenter_cs;
    uint32_t sysenter_esp;
    uint32_t sysenter_eip;
};

void priv32_init(void);
uint8_t priv32_ring(void);
void priv32_enter_user(void);
void priv32_enter_kernel(void);
int priv32_is_user(void);
uint16_t priv32_user_code_selector(void);
uint16_t priv32_user_data_selector(void);
uint8_t priv32_descriptor_dpl(arch_descriptor_t desc);
arch_descriptor_t priv32_user_code_descriptor(void);
arch_descriptor_t priv32_user_data_descriptor(void);
uint32_t priv32_page_flags_user(uint32_t flags);
int priv32_page_user_allowed(uint32_t flags);
int priv32_address_user_ok(uint32_t address);
void priv32_set_esp0(uint32_t esp0);
uint32_t priv32_get_esp0(void);
uint32_t priv32_syscall(uint32_t number, uint32_t arg0, uint32_t arg1);
uint32_t priv32_last_number(void);
uint32_t priv32_last_status(void);
uint32_t priv32_syscall_count(void);
const struct priv32_state *priv32_state(void);
int priv32_self_test(void);

#endif
