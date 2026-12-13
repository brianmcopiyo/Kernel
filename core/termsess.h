#ifndef CORE_TERMSESS_H
#define CORE_TERMSESS_H

#include <stdint.h>

#define TERMSESS_COUNT 4U
#define TERMSESS_SPLIT_NONE 0U
#define TERMSESS_SPLIT_HORIZ 1U
#define TERMSESS_SPLIT_VERT 2U

struct termsess_slot {
    uint32_t id;
    uint32_t active;
    uint32_t rows;
    uint32_t cols;
    uint32_t cursor_row;
    uint32_t cursor_col;
};

struct termsess_state {
    uint32_t current;
    uint32_t split;
    uint32_t panes;
    uint32_t status;
};

void termsess_init(void);
int termsess_select(uint32_t id);
uint32_t termsess_current(void);
int termsess_set_split(uint32_t mode);
uint32_t termsess_split(void);
uint32_t termsess_panes(void);
const struct termsess_slot *termsess_get(uint32_t id);
const struct termsess_state *termsess_get_state(void);
int termsess_self_test(void);

#endif
