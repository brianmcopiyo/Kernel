#include "termlog.h"
#include "../drivers/bus/rtc.h"

static struct termlog_entry termlog_ring[TERMLOG_CAP];
static struct termlog_state termlog_st;
static uint32_t termlog_head = 0;

static void termlog_copy(char *dst, const char *src, uint32_t cap) {
    uint32_t i = 0;
    if (!dst || cap == 0U) {
        return;
    }
    if (!src) {
        dst[0] = '\0';
        return;
    }
    while (src[i] != '\0' && i + 1U < cap) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

static int termlog_match(const char *hay, const char *needle) {
    uint32_t i;
    uint32_t j;
    if (!hay || !needle || needle[0] == '\0') {
        return 0;
    }
    for (i = 0; hay[i] != '\0'; i++) {
        for (j = 0; needle[j] != '\0' && hay[i + j] == needle[j]; j++) {
        }
        if (needle[j] == '\0') {
            return 1;
        }
    }
    return 0;
}

void termlog_init(void) {
    uint32_t i;
    for (i = 0; i < TERMLOG_CAP; i++) {
        termlog_ring[i].used = 0;
        termlog_ring[i].level = 0;
        termlog_ring[i].code = 0;
        termlog_ring[i].stamp = 0;
        termlog_ring[i].category[0] = '\0';
        termlog_ring[i].tag[0] = '\0';
    }
    termlog_head = 0;
    termlog_st.count = 0;
    termlog_st.dropped = 0;
    termlog_st.filter = TERMLOG_TRACE;
    termlog_st.last_level = TERMLOG_INFO;
    termlog_st.status = TERMLOG_STATUS_OK;
}

int termlog_write(uint32_t level, uint32_t code, const char *category, const char *tag) {
    struct termlog_entry *entry;
    if (level > TERMLOG_FATAL) {
        termlog_st.status = TERMLOG_STATUS_RANGE;
        return -1;
    }
    if (level < termlog_st.filter) {
        termlog_st.status = TERMLOG_STATUS_FILTER;
        return 0;
    }
    if (termlog_st.count >= TERMLOG_CAP) {
        termlog_st.dropped = termlog_st.dropped + 1U;
    }
    entry = &termlog_ring[termlog_head];
    termlog_head = (termlog_head + 1U) % TERMLOG_CAP;
    if (termlog_st.count < TERMLOG_CAP) {
        termlog_st.count = termlog_st.count + 1U;
    }
    entry->level = level;
    entry->code = code;
    entry->stamp = rtc_uptime_seconds();
    termlog_copy(entry->category, category, TERMLOG_CAT_LEN);
    termlog_copy(entry->tag, tag, TERMLOG_TAG_LEN);
    entry->used = 1U;
    termlog_st.last_level = level;
    termlog_st.status = TERMLOG_STATUS_OK;
    return 0;
}

int termlog_set_filter(uint32_t min_level) {
    if (min_level > TERMLOG_FATAL) {
        termlog_st.status = TERMLOG_STATUS_RANGE;
        return -1;
    }
    termlog_st.filter = min_level;
    termlog_st.status = TERMLOG_STATUS_OK;
    return 0;
}

uint32_t termlog_filter(void) {
    return termlog_st.filter;
}

uint32_t termlog_count(void) {
    return termlog_st.count;
}

uint32_t termlog_last_level(void) {
    return termlog_st.last_level;
}

uint32_t termlog_status(void) {
    return termlog_st.status;
}

int termlog_search(const char *needle, uint32_t *hits) {
    uint32_t i;
    uint32_t count = 0;
    for (i = 0; i < TERMLOG_CAP; i++) {
        if (!termlog_ring[i].used) {
            continue;
        }
        if (termlog_match(termlog_ring[i].tag, needle) ||
            termlog_match(termlog_ring[i].category, needle)) {
            count = count + 1U;
        }
    }
    if (hits) {
        *hits = count;
    }
    termlog_st.status = TERMLOG_STATUS_OK;
    return 0;
}

const struct termlog_entry *termlog_get(uint32_t index) {
    if (index >= termlog_st.count) {
        return 0;
    }
    if (termlog_st.count < TERMLOG_CAP) {
        if (!termlog_ring[index].used) {
            return 0;
        }
        return &termlog_ring[index];
    }
    {
        uint32_t pos = (termlog_head + index) % TERMLOG_CAP;
        if (!termlog_ring[pos].used) {
            return 0;
        }
        return &termlog_ring[pos];
    }
}

const struct termlog_state *termlog_get_state(void) {
    return &termlog_st;
}

int termlog_self_test(void) {
    uint32_t hits = 0;
    termlog_init();
    if (termlog_write(TERMLOG_INFO, 1U, "shell", "boot") != 0) {
        return -1;
    }
    if (termlog_write(TERMLOG_WARN, 2U, "term", "wrap") != 0) {
        return -1;
    }
    if (termlog_count() != 2U || termlog_last_level() != TERMLOG_WARN) {
        return -1;
    }
    if (termlog_search("boot", &hits) != 0 || hits == 0U) {
        return -1;
    }
    if (termlog_set_filter(TERMLOG_TRACE) != 0 || termlog_write(TERMLOG_FATAL + 1U, 0U, "x", "y") == 0) {
        return -1;
    }
    return 0;
}
