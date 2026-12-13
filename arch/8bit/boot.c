#include "width.h"
#include "irq.h"
#include "sched.h"
#include "priv.h"
#include "blk.h"
#include "net.h"
#include "audit.h"
#include "ipc.h"
#include "coreinv.h"
#include "video.h"
#include "term.h"
#include "../variant.h"

extern char variant_profile_width;

static volatile uint8_t variant_probe;
static volatile uint8_t variant_window[ARCH_PAGE_SIZE];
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
    uint8_t offset = variant_zero_page_offset(0x01A5U);
    arch_bank_t bank = variant_bank_select(0x02U);
    variant_probe = variant_word_narrow(0x1A5U);
    variant_probe = variant_add8_wrap(variant_probe, 0x80U);
    variant_probe = variant_add8_sat(0xF0U, 0x20U);
    variant_probe = variant_bank_offset(offset);
    variant_bus_write8((uint8_t *)variant_window, variant_bank_offset(offset), variant_probe);
    variant_probe = variant_bus_read8((const uint8_t *)variant_window, offset);
    (void)variant_is_zero_page(offset);
    (void)variant_bank_compose(bank, offset);
    (void)variant_extent_ok((uint64_t)offset, 16ULL);
    (void)ARCH_BUS_BYTES;
    irq8_init();
    sched8_init();
    priv8_init();
    blk8_init();
    net8_init();
    audit8_init();
    ipc8_init();
    core8_init();
    vid8_init();
    term8_init();
    variant_check_state = (variant_self_test() == 0 && irq8_self_test() == 0 &&
                           sched8_self_test() == 0 && priv8_self_test() == 0 &&
                           blk8_self_test() == 0 && net8_self_test() == 0 &&
                           audit8_self_test() == 0 && ipc8_self_test() == 0 &&
                           core8_self_test() == 0 && vid8_self_test() == 0 &&
                           term8_self_test() == 0) ? 1 : 0;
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
    return 16ULL;
}

uint64_t variant_link_width(void) {
    return (uint64_t)(uintptr_t)&variant_profile_width;
}
