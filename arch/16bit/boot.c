#include "width.h"
#include "interrupt.h"
#include "sched.h"
#include "priv.h"
#include "blk.h"
#include "net.h"
#include "dma.h"
#include "ipc.h"
#include "coreinv.h"
#include "video.h"
#include "term.h"
#include "../variant.h"

extern char variant_profile_width;

static volatile uint32_t variant_probe;
static volatile int variant_check_state = 0;

int variant_extent_ok(uint64_t base, uint64_t length) {
    if (length == 0ULL || length > ARCH_EXTENT_LIMIT) {
        return 0;
    }
    if (base > ARCH_ADDR_LIMIT) {
        return 0;
    }
    if (base + length < base) {
        return 0;
    }
    if (base + length - 1ULL > ARCH_ADDR_LIMIT) {
        return 0;
    }
    return 1;
}

void variant_boot_init(void) {
    arch_offset_t offset = variant_offset16_add(variant_offset16(0x12345U), 0x0010U);
    variant_probe = variant_cs_ip(0xF000U, variant_align16_up(offset));
    variant_probe ^= variant_ds_si(0x0040U, variant_para_align16(offset));
    variant_probe ^= variant_segment_address(0x1234U, 0x0000U);
    variant_probe ^= variant_segment_address(0xFFFFU, 0xFFFFU);
    (void)variant_extent_ok((uint64_t)variant_offset16(variant_probe), 32ULL);
    (void)variant_mask16(variant_probe);
    interrupt16_init();
    sched16_init();
    priv16_init();
    blk16_init();
    net16_init();
    dma16_init();
    ipc16_init();
    core16_init();
    vid16_init();
    term16_init();
    variant_check_state = (variant_self_test() == 0 && interrupt16_self_test() == 0 &&
                           sched16_self_test() == 0 && priv16_self_test() == 0 &&
                           blk16_self_test() == 0 && net16_self_test() == 0 &&
                           dma16_self_test() == 0 && ipc16_self_test() == 0 &&
                           core16_self_test() == 0 && vid16_self_test() == 0 &&
                           term16_self_test() == 0) ? 1 : 0;
}

int variant_self_check_ok(void) {
    return variant_check_state;
}

const char *variant_name(void) {
    return ARCH_VARIANT_NAME;
}

const char *variant_label(void) {
    return ARCH_VARIANT_LABEL;
}

const char *variant_profile(void) {
    return ARCH_VARIANT_PROFILE;
}

unsigned int variant_width_bits(void) {
    return ARCH_WIDTH_BITS;
}

unsigned int variant_word_bits(void) {
    return ARCH_WORD_BITS;
}

unsigned int variant_addr_bits(void) {
    return ARCH_ADDR_BITS;
}

uint64_t variant_kernel_base(void) {
    return ARCH_KERNEL_BASE;
}

uint64_t variant_extent_span(void) {
    return 32ULL;
}

uint64_t variant_link_width(void) {
    return (uint64_t)(uintptr_t)&variant_profile_width;
}
