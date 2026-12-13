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
static volatile uint64_t variant_descriptor_sample;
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
    arch_addr_t address = variant_page_align(0xC0001234U);
    variant_probe = variant_page_index(address);
    variant_probe ^= variant_page_dir_index(0xC0001234U);
    variant_probe ^= variant_page_table_index(0xC0001234U);
    variant_probe ^= variant_page_offset32(0xC0001234U);
    variant_probe ^= variant_reg_store32(variant_reg_load32(0xC0000000U));
    variant_descriptor_sample = variant_descriptor_pack(0xC0000000U, 0x000FFFFFU, 0x9AU, 0x0CU);
    variant_descriptor_sample ^= variant_gate_pack(0xC0000100U, 0x0008U, 0x8EU);
    variant_descriptor_sample ^= interrupt32_gate_pack(0xC0000200U, 0x0008U, interrupt32_type_attr(GATE32_KIND_TRAP, 0U));
    interrupt32_init();
    sched32_init();
    priv32_init();
    blk32_init();
    net32_init();
    dma32_init();
    ipc32_init();
    core32_init();
    fb32_init();
    term32_init();
    (void)variant_extent_ok(ARCH_KERNEL_BASE, (uint64_t)ARCH_PAGE_SIZE);
    (void)variant_descriptor_sample;
    (void)ARCH_DESCRIPTOR_PRESENT;
    variant_check_state = (variant_self_test() == 0 && interrupt32_self_test() == 0 &&
                           sched32_self_test() == 0 && priv32_self_test() == 0 &&
                           blk32_self_test() == 0 && net32_self_test() == 0 &&
                           dma32_self_test() == 0 && ipc32_self_test() == 0 &&
                           core32_self_test() == 0 && fb32_self_test() == 0 &&
                           term32_self_test() == 0) ? 1 : 0;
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
    return (uint64_t)ARCH_PAGE_SIZE;
}

uint64_t variant_link_width(void) {
    return (uint64_t)(uintptr_t)&variant_profile_width;
}
