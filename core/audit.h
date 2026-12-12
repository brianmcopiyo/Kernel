#ifndef CORE_AUDIT_H
#define CORE_AUDIT_H

#include <stdint.h>

#define AUDIT_RING_CAP 64U

#define AUDIT_KIND_NONE 0U
#define AUDIT_KIND_PRIV 1U
#define AUDIT_KIND_SYSCALL 2U
#define AUDIT_KIND_FAULT 3U
#define AUDIT_KIND_CONFIG 4U
#define AUDIT_KIND_DMA 5U
#define AUDIT_KIND_POWER 6U
#define AUDIT_KIND_POLICY 7U

struct audit_event {
    uint8_t used;
    uint8_t kind;
    uint32_t code;
    uint64_t ticks;
    uint64_t stamp;
};

void audit_init(void);
uint64_t audit_count(void);
uint64_t audit_dropped(void);
uint64_t audit_next_stamp(void);
int audit_record(uint8_t kind, uint32_t code, uint64_t ticks);
const struct audit_event *audit_get(uint32_t index);
int audit_self_test(void);

#endif
