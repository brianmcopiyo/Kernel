#ifndef DRIVERS_DEVREG_H
#define DRIVERS_DEVREG_H

#include <stdint.h>

#define DEVREG_CAP 16U
#define DEVREG_NAME_LEN 16U

#define DEVREG_KIND_CHAR 1U
#define DEVREG_KIND_BLOCK 2U
#define DEVREG_KIND_NET 3U
#define DEVREG_KIND_CONSOLE 4U

struct devreg_entry {
    char name[DEVREG_NAME_LEN];
    uint8_t used;
    uint8_t kind;
    uint32_t major;
    uint32_t minor;
    uint64_t opens;
    uint64_t reads;
    uint64_t writes;
};

struct console_session {
    uint32_t echo;
    uint32_t verbosity;
    uint32_t cols;
    uint32_t rows;
    uint64_t lines;
    uint64_t keystrokes;
};

void devreg_init(void);
uint32_t devreg_count(void);
int devreg_register(const char *name, uint8_t kind, uint32_t major, uint32_t minor);
int devreg_open(const char *name);
int devreg_note_read(const char *name, uint64_t bytes);
int devreg_note_write(const char *name, uint64_t bytes);
const struct devreg_entry *devreg_get(uint32_t index);
void console_session_init(void);
void console_session_get(struct console_session *out);
int console_session_set_echo(uint32_t on);
int console_session_set_verbosity(uint32_t level);
int console_session_note_line(void);
int console_session_note_key(void);
int devreg_self_test(void);

#endif
