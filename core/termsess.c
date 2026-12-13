#include "termsess.h"
#include "textmetric.h"
#include "../drivers/console/console.h"

static struct termsess_slot termsess_slots[TERMSESS_COUNT];
static struct termsess_state termsess_st;

void termsess_init(void) {
    uint32_t i;
    uint64_t cols = 80;
    uint64_t rows = 25;
    console_get_dimensions(&cols, &rows);
    if (cols == 0ULL) {
        cols = 80ULL;
    }
    if (rows == 0ULL) {
        rows = 25ULL;
    }
    for (i = 0; i < TERMSESS_COUNT; i++) {
        termsess_slots[i].id = i;
        termsess_slots[i].active = (i == 0U) ? 1U : 0U;
        termsess_slots[i].rows = (uint32_t)rows;
        termsess_slots[i].cols = (uint32_t)cols;
        termsess_slots[i].cursor_row = (uint32_t)textmetric_margin_top();
        termsess_slots[i].cursor_col = (uint32_t)textmetric_margin_left();
    }
    termsess_st.current = 0;
    termsess_st.split = TERMSESS_SPLIT_NONE;
    termsess_st.panes = 1;
    termsess_st.status = 0;
}

int termsess_select(uint32_t id) {
    uint32_t i;
    if (id >= TERMSESS_COUNT) {
        termsess_st.status = 1;
        return -1;
    }
    for (i = 0; i < TERMSESS_COUNT; i++) {
        termsess_slots[i].active = 0;
    }
    termsess_slots[id].active = 1;
    termsess_st.current = id;
    termsess_st.status = 0;
    return 0;
}

uint32_t termsess_current(void) {
    return termsess_st.current;
}

int termsess_set_split(uint32_t mode) {
    if (mode > TERMSESS_SPLIT_VERT) {
        termsess_st.status = 1;
        return -1;
    }
    termsess_st.split = mode;
    termsess_st.panes = (mode == TERMSESS_SPLIT_NONE) ? 1U : 2U;
    termsess_st.status = 0;
    return 0;
}

uint32_t termsess_split(void) {
    return termsess_st.split;
}

uint32_t termsess_panes(void) {
    return termsess_st.panes;
}

const struct termsess_slot *termsess_get(uint32_t id) {
    if (id >= TERMSESS_COUNT) {
        return 0;
    }
    return &termsess_slots[id];
}

const struct termsess_state *termsess_get_state(void) {
    return &termsess_st;
}

int termsess_self_test(void) {
    termsess_init();
    if (termsess_select(1U) != 0 || termsess_current() != 1U) {
        return -1;
    }
    if (termsess_set_split(TERMSESS_SPLIT_HORIZ) != 0 || termsess_panes() != 2U) {
        return -1;
    }
    if (termsess_select(TERMSESS_COUNT) == 0) {
        return -1;
    }
    (void)termsess_select(0U);
    (void)termsess_set_split(TERMSESS_SPLIT_NONE);
    return 0;
}
