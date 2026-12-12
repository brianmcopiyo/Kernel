#ifndef ARCH_16BIT_INTERRUPT_H
#define ARCH_16BIT_INTERRUPT_H

#include <stdint.h>
#include "width.h"

#define INTERRUPT16_VECTOR_COUNT 256U
#define INTERRUPT16_ENTRY_BYTES 4U

#define EXC16_DIV 0U
#define EXC16_STEP 1U
#define EXC16_NMI 2U
#define EXC16_BP 3U
#define EXC16_OF 4U
#define EXC16_BOUND 5U
#define EXC16_UD 6U
#define EXC16_NM 7U
#define EXC16_DF 8U
#define EXC16_SS 12U
#define EXC16_GP 13U
#define EXC16_PF 14U

struct interrupt16_entry {
    uint16_t offset;
    uint16_t segment;
};

struct exception16_record {
    uint8_t vector;
    uint8_t trap;
    uint16_t cs;
    uint16_t ip;
    uint16_t ss;
    uint16_t sp;
    uint32_t linear;
    uint32_t limit_ok;
    uint32_t range_ok;
    uint32_t count;
    uint32_t recovered;
};

void interrupt16_init(void);
void interrupt16_set_vector(uint8_t vector, uint16_t segment, uint16_t offset);
struct interrupt16_entry interrupt16_get_vector(uint8_t vector);
uint16_t interrupt16_vector_offset(uint8_t vector);
uint16_t interrupt16_vector_segment(uint8_t vector);
uint32_t interrupt16_vector_linear(uint8_t vector);
uint32_t interrupt16_vector_count(void);
int interrupt16_linear_ok(uint32_t linear);
int interrupt16_segment_limit_ok(uint16_t segment, uint16_t offset);
int interrupt16_self_test(void);

void exception16_dispatch(uint8_t vector, uint16_t cs, uint16_t ip, uint16_t ss, uint16_t sp, int trap);
const struct exception16_record *exception16_last(void);
const struct exception16_record *exception16_last_trap(void);
const char *exception16_vector_name(uint8_t vector);
int exception16_probe_linear(uint32_t linear);

#endif
