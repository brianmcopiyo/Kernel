#ifndef CORE_SYSCALL_H
#define CORE_SYSCALL_H

#include <stdint.h>

#define SYSCALL_RING0 0U
#define SYSCALL_RING3 3U

#define IA32_STAR 0xC0000081ULL
#define IA32_LSTAR 0xC0000082ULL
#define IA32_FMASK 0xC0000084ULL
#define IA32_EFER 0xC0000080ULL
#define IA32_EFER_SCE (1ULL << 0)

#define SYSCALL_NR_NOP 0ULL
#define SYSCALL_NR_GETRING 1ULL
#define SYSCALL_NR_WRITE 2ULL
#define SYSCALL_NR_READ 3ULL
#define SYSCALL_NR_YIELD 4ULL
#define SYSCALL_NR_PTRCHECK 5ULL
#define SYSCALL_NR_EVENT 6ULL
#define SYSCALL_NR_SURFACE 7ULL

#define SYSCALL_OK 0ULL
#define SYSCALL_ERR_DENIED 1ULL
#define SYSCALL_ERR_BADNUM 2ULL
#define SYSCALL_ERR_BADPTR 3ULL
#define SYSCALL_ERR_FAULT 4ULL

struct syscall_state {
    uint32_t ring;
    uint16_t user_cs;
    uint16_t user_ds;
    uint16_t kernel_cs;
    uint16_t kernel_ss;
    uint64_t rsp0;
    uint64_t star;
    uint64_t lstar;
    uint64_t fmask;
    uint64_t efer;
    uint64_t last_number;
    uint64_t last_arg0;
    uint64_t last_arg1;
    uint64_t last_status;
    uint64_t call_count;
};

void syscall_init(void);
uint32_t syscall_ring(void);
void syscall_enter_user(void);
void syscall_enter_kernel(void);
int syscall_is_user(void);
uint16_t syscall_user_code_selector(void);
uint16_t syscall_user_data_selector(void);
uint64_t syscall_get_rsp0(void);
void syscall_set_rsp0(uint64_t rsp0);
uint64_t syscall_get_star(void);
uint64_t syscall_get_lstar(void);
uint64_t syscall_get_fmask(void);
int syscall_user_pointer_ok(uint64_t address, uint64_t length);
uint64_t syscall_dispatch(uint64_t number, uint64_t arg0, uint64_t arg1, uint64_t arg2, uint64_t arg3, uint64_t arg4, uint64_t arg5);
const struct syscall_state *syscall_get_state(void);
int syscall_self_test(void);

#endif
