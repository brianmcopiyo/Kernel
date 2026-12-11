#include "tss.h"
#include "gdt.h"
#include <stddef.h>
#include <stdint.h>

static struct tss64 kernel_tss;
static uint8_t ist_df_stack[TSS_STACK_BYTES] __attribute__((aligned(16)));
static uint8_t ist_nm_stack[TSS_STACK_BYTES] __attribute__((aligned(16)));
static uint8_t ist_mc_stack[TSS_STACK_BYTES] __attribute__((aligned(16)));
static uint8_t rsp0_stack[TSS_STACK_BYTES] __attribute__((aligned(16)));

struct tss64 *tss_get(void) {
    return &kernel_tss;
}

void tss_init(void) {
    uint8_t *bytes = (uint8_t *)&kernel_tss;
    for (size_t i = 0; i < sizeof(kernel_tss); i++) {
        bytes[i] = 0;
    }
    kernel_tss.rsp0 = (uint64_t)(uintptr_t)&rsp0_stack[TSS_STACK_BYTES];
    kernel_tss.ist1 = (uint64_t)(uintptr_t)&ist_df_stack[TSS_STACK_BYTES];
    kernel_tss.ist2 = (uint64_t)(uintptr_t)&ist_nm_stack[TSS_STACK_BYTES];
    kernel_tss.ist3 = (uint64_t)(uintptr_t)&ist_mc_stack[TSS_STACK_BYTES];
    kernel_tss.iomap_base = (uint16_t)sizeof(kernel_tss);
    gdt_load_tss(&kernel_tss);
}
