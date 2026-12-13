#ifndef CORE_TERMLOG_H
#define CORE_TERMLOG_H

#include <stdint.h>

#define TERMLOG_CAP 48U
#define TERMLOG_TAG_LEN 12U
#define TERMLOG_CAT_LEN 12U

#define TERMLOG_TRACE 0U
#define TERMLOG_DEBUG 1U
#define TERMLOG_INFO 2U
#define TERMLOG_SUCCESS 3U
#define TERMLOG_WARN 4U
#define TERMLOG_ERROR 5U
#define TERMLOG_FATAL 6U

#define TERMLOG_STATUS_OK 0U
#define TERMLOG_STATUS_RANGE 1U
#define TERMLOG_STATUS_FILTER 2U

struct termlog_entry {
    uint32_t level;
    uint32_t code;
    uint64_t stamp;
    char category[TERMLOG_CAT_LEN];
    char tag[TERMLOG_TAG_LEN];
    uint8_t used;
};

struct termlog_state {
    uint32_t count;
    uint32_t dropped;
    uint32_t filter;
    uint32_t last_level;
    uint32_t status;
};

void termlog_init(void);
int termlog_write(uint32_t level, uint32_t code, const char *category, const char *tag);
int termlog_set_filter(uint32_t min_level);
uint32_t termlog_filter(void);
uint32_t termlog_count(void);
uint32_t termlog_last_level(void);
uint32_t termlog_status(void);
int termlog_search(const char *needle, uint32_t *hits);
const struct termlog_entry *termlog_get(uint32_t index);
const struct termlog_state *termlog_get_state(void);
int termlog_self_test(void);

#endif
