#include "interrupt.h"

static struct interrupt16_entry ivt16_table[INTERRUPT16_VECTOR_COUNT];
static struct exception16_record last_exception16;
static struct exception16_record last_trap16;

void interrupt16_set_vector(uint8_t vector, uint16_t segment, uint16_t offset) {
    ivt16_table[vector].segment = segment;
    ivt16_table[vector].offset = variant_offset16(offset);
}

struct interrupt16_entry interrupt16_get_vector(uint8_t vector) {
    return ivt16_table[vector];
}

uint16_t interrupt16_vector_offset(uint8_t vector) {
    return ivt16_table[vector].offset;
}

uint16_t interrupt16_vector_segment(uint8_t vector) {
    return ivt16_table[vector].segment;
}

uint32_t interrupt16_vector_linear(uint8_t vector) {
    return variant_segment_address(ivt16_table[vector].segment, ivt16_table[vector].offset);
}

uint32_t interrupt16_vector_count(void) {
    return INTERRUPT16_VECTOR_COUNT;
}

int interrupt16_linear_ok(uint32_t linear) {
    return (linear <= ARCH_REAL_LIMIT) ? 1 : 0;
}

int interrupt16_segment_limit_ok(uint16_t segment, uint16_t offset) {
    if (!variant_segment_fits(segment, offset)) {
        return 0;
    }
    return interrupt16_linear_ok(variant_segment_address(segment, offset));
}

void interrupt16_init(void) {
    uint32_t i;
    for (i = 0; i < INTERRUPT16_VECTOR_COUNT; i++) {
        interrupt16_set_vector((uint8_t)i, 0xF000U, (uint16_t)(0x1000U + (i * 4U)));
    }
    interrupt16_set_vector(EXC16_DIV, 0xF000U, 0x0100U);
    interrupt16_set_vector(EXC16_BP, 0xF000U, 0x0200U);
    interrupt16_set_vector(EXC16_OF, 0xF000U, 0x0300U);
    last_exception16.vector = 0;
    last_exception16.trap = 0;
    last_exception16.cs = 0;
    last_exception16.ip = 0;
    last_exception16.ss = 0;
    last_exception16.sp = 0;
    last_exception16.linear = 0;
    last_exception16.limit_ok = 1;
    last_exception16.range_ok = 1;
    last_exception16.count = 0;
    last_exception16.recovered = 0;
    last_trap16 = last_exception16;
}

const char *exception16_vector_name(uint8_t vector) {
    switch (vector) {
    case EXC16_DIV:
        return "#DE";
    case EXC16_STEP:
        return "#DB";
    case EXC16_NMI:
        return "#NMI";
    case EXC16_BP:
        return "#BP";
    case EXC16_OF:
        return "#OF";
    case EXC16_BOUND:
        return "#BR";
    case EXC16_UD:
        return "#UD";
    case EXC16_NM:
        return "#NM";
    case EXC16_DF:
        return "#DF";
    case EXC16_SS:
        return "#SS";
    case EXC16_GP:
        return "#GP";
    case EXC16_PF:
        return "#PF";
    default:
        return "IRQ";
    }
}

const struct exception16_record *exception16_last(void) {
    return &last_exception16;
}

const struct exception16_record *exception16_last_trap(void) {
    return &last_trap16;
}

void exception16_dispatch(uint8_t vector, uint16_t cs, uint16_t ip, uint16_t ss, uint16_t sp, int trap) {
    uint32_t linear;
    if (!variant_segment_fits(cs, ip) || !variant_segment_fits(ss, sp)) {
        last_exception16.vector = vector;
        last_exception16.trap = trap ? 1U : 0U;
        last_exception16.cs = cs;
        last_exception16.ip = variant_offset16(ip);
        last_exception16.ss = ss;
        last_exception16.sp = variant_offset16(sp);
        last_exception16.linear = 0;
        last_exception16.limit_ok = 0;
        last_exception16.range_ok = 0;
        last_exception16.recovered = 1U;
        last_exception16.count += 1U;
        if (trap) {
            last_trap16 = last_exception16;
        }
        return;
    }
    linear = variant_cs_ip(cs, ip);
    last_exception16.vector = vector;
    last_exception16.trap = trap ? 1U : 0U;
    last_exception16.cs = cs;
    last_exception16.ip = variant_offset16(ip);
    last_exception16.ss = ss;
    last_exception16.sp = variant_offset16(sp);
    last_exception16.linear = linear;
    last_exception16.limit_ok = (uint32_t)interrupt16_segment_limit_ok(cs, ip);
    last_exception16.range_ok = (uint32_t)interrupt16_linear_ok(linear);
    last_exception16.recovered = 0;
    last_exception16.count += 1U;
    if (trap) {
        last_trap16 = last_exception16;
    }
}

int exception16_probe_linear(uint32_t linear) {
    if (!interrupt16_linear_ok(linear)) {
        exception16_dispatch(EXC16_GP, 0xF000U, 0x0100U, 0x0000U, 0xFFFEU, 0);
        last_exception16.linear = linear;
        last_exception16.limit_ok = 0;
        last_exception16.range_ok = 0;
        last_exception16.recovered = 1U;
        return -1;
    }
    return 0;
}

int interrupt16_self_test(void) {
    struct interrupt16_entry entry;
    const struct exception16_record *rec;

    interrupt16_init();
    if (interrupt16_vector_count() != INTERRUPT16_VECTOR_COUNT) {
        return -1;
    }
    entry = interrupt16_get_vector(EXC16_DIV);
    if (entry.segment != 0xF000U || entry.offset != 0x0100U) {
        return -1;
    }
    if (interrupt16_vector_linear(EXC16_DIV) != variant_cs_ip(0xF000U, 0x0100U)) {
        return -1;
    }
    if (!interrupt16_segment_limit_ok(0x07C0U, 0x0100U)) {
        return -1;
    }
    if (interrupt16_linear_ok(0x100000U)) {
        return -1;
    }
    if (exception16_probe_linear(0x100000U) != -1) {
        return -1;
    }
    rec = exception16_last();
    if (rec->vector != EXC16_GP || rec->recovered != 1U || rec->range_ok != 0U) {
        return -1;
    }
    exception16_dispatch(EXC16_BP, 0x07C0U, 0x0100U, 0x0000U, 0x0400U, 1);
    if (exception16_last_trap()->trap != 1U || exception16_last_trap()->vector != EXC16_BP) {
        return -1;
    }
    if (variant_cs_ip(0x07C0U, 0x0100U) != 0x7D00U) {
        return -1;
    }
    return 0;
}
