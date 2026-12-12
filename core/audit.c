#include "audit.h"

static struct audit_event audit_ring[AUDIT_RING_CAP];
static uint32_t audit_head = 0;
static uint32_t audit_used = 0;
static uint64_t audit_drop = 0;
static uint64_t audit_stamp = 1;

void audit_init(void) {
    uint32_t i;
    for (i = 0; i < AUDIT_RING_CAP; i++) {
        audit_ring[i].used = 0;
        audit_ring[i].kind = AUDIT_KIND_NONE;
        audit_ring[i].code = 0;
        audit_ring[i].ticks = 0;
        audit_ring[i].stamp = 0;
    }
    audit_head = 0;
    audit_used = 0;
    audit_drop = 0;
    audit_stamp = 1;
}

uint64_t audit_count(void) {
    return (uint64_t)audit_used;
}

uint64_t audit_dropped(void) {
    return audit_drop;
}

uint64_t audit_next_stamp(void) {
    return audit_stamp;
}

int audit_record(uint8_t kind, uint32_t code, uint64_t ticks) {
    uint32_t index;
    if (kind == AUDIT_KIND_NONE) {
        return -1;
    }
    if (audit_used >= AUDIT_RING_CAP) {
        audit_drop = audit_drop + 1ULL;
        audit_ring[audit_head].used = 0;
        audit_head = (audit_head + 1U) % AUDIT_RING_CAP;
        audit_used = AUDIT_RING_CAP - 1U;
    }
    index = (audit_head + audit_used) % AUDIT_RING_CAP;
    audit_ring[index].used = 1;
    audit_ring[index].kind = kind;
    audit_ring[index].code = code;
    audit_ring[index].ticks = ticks;
    audit_ring[index].stamp = audit_stamp;
    audit_stamp = audit_stamp + 1ULL;
    audit_used = audit_used + 1U;
    return 0;
}

const struct audit_event *audit_get(uint32_t index) {
    uint32_t real;
    if (index >= audit_used) {
        return 0;
    }
    real = (audit_head + index) % AUDIT_RING_CAP;
    return &audit_ring[real];
}

int audit_self_test(void) {
    const struct audit_event *ev;
    audit_init();
    if (audit_record(AUDIT_KIND_PRIV, 1U, 10ULL) != 0) {
        return -1;
    }
    if (audit_record(AUDIT_KIND_SYSCALL, 2U, 11ULL) != 0) {
        return -1;
    }
    if (audit_count() != 2ULL) {
        return -1;
    }
    ev = audit_get(0);
    if (!ev || ev->kind != AUDIT_KIND_PRIV || ev->ticks != 10ULL) {
        return -1;
    }
    return 0;
}
