#include "devreg.h"

static struct devreg_entry devreg_table[DEVREG_CAP];
static uint32_t devreg_used = 0;
static struct console_session console_state;

static int devreg_name_eq(const char *a, const char *b) {
    uint32_t i = 0;
    if (!a || !b) {
        return 0;
    }
    while (a[i] && b[i] && i < DEVREG_NAME_LEN) {
        if (a[i] != b[i]) {
            return 0;
        }
        i++;
    }
    return a[i] == b[i];
}

static void devreg_name_copy(char *dst, const char *src) {
    uint32_t i = 0;
    if (!dst) {
        return;
    }
    if (!src) {
        dst[0] = '\0';
        return;
    }
    while (src[i] && i + 1U < DEVREG_NAME_LEN) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

void console_session_init(void) {
    console_state.echo = 1U;
    console_state.verbosity = 1U;
    console_state.cols = 80U;
    console_state.rows = 25U;
    console_state.lines = 0;
    console_state.keystrokes = 0;
}

void devreg_init(void) {
    uint32_t i;
    uint32_t j;
    for (i = 0; i < DEVREG_CAP; i++) {
        devreg_table[i].used = 0;
        devreg_table[i].kind = 0;
        devreg_table[i].major = 0;
        devreg_table[i].minor = 0;
        devreg_table[i].opens = 0;
        devreg_table[i].reads = 0;
        devreg_table[i].writes = 0;
        for (j = 0; j < DEVREG_NAME_LEN; j++) {
            devreg_table[i].name[j] = '\0';
        }
    }
    devreg_used = 0;
    console_session_init();
    (void)devreg_register("console", DEVREG_KIND_CONSOLE, 5U, 0U);
    (void)devreg_register("ttyS0", DEVREG_KIND_CHAR, 4U, 64U);
}

uint32_t devreg_count(void) {
    return devreg_used;
}

int devreg_register(const char *name, uint8_t kind, uint32_t major, uint32_t minor) {
    uint32_t i;
    if (!name || !name[0]) {
        return -1;
    }
    for (i = 0; i < DEVREG_CAP; i++) {
        if (devreg_table[i].used && devreg_name_eq(devreg_table[i].name, name)) {
            return (int)i;
        }
    }
    for (i = 0; i < DEVREG_CAP; i++) {
        if (!devreg_table[i].used) {
            devreg_table[i].used = 1;
            devreg_name_copy(devreg_table[i].name, name);
            devreg_table[i].kind = kind;
            devreg_table[i].major = major;
            devreg_table[i].minor = minor;
            devreg_used = devreg_used + 1U;
            return (int)i;
        }
    }
    return -1;
}

static struct devreg_entry *devreg_find(const char *name) {
    uint32_t i;
    for (i = 0; i < DEVREG_CAP; i++) {
        if (devreg_table[i].used && devreg_name_eq(devreg_table[i].name, name)) {
            return &devreg_table[i];
        }
    }
    return 0;
}

int devreg_open(const char *name) {
    struct devreg_entry *entry = devreg_find(name);
    if (!entry) {
        return -1;
    }
    entry->opens = entry->opens + 1ULL;
    return 0;
}

int devreg_note_read(const char *name, uint64_t bytes) {
    struct devreg_entry *entry = devreg_find(name);
    if (!entry) {
        return -1;
    }
    entry->reads = entry->reads + bytes;
    return 0;
}

int devreg_note_write(const char *name, uint64_t bytes) {
    struct devreg_entry *entry = devreg_find(name);
    if (!entry) {
        return -1;
    }
    entry->writes = entry->writes + bytes;
    return 0;
}

const struct devreg_entry *devreg_get(uint32_t index) {
    if (index >= DEVREG_CAP) {
        return 0;
    }
    return &devreg_table[index];
}

void console_session_get(struct console_session *out) {
    if (!out) {
        return;
    }
    *out = console_state;
}

int console_session_set_echo(uint32_t on) {
    console_state.echo = on ? 1U : 0U;
    return 0;
}

int console_session_set_verbosity(uint32_t level) {
    if (level > 2U) {
        return -1;
    }
    console_state.verbosity = level;
    return 0;
}

int console_session_note_line(void) {
    console_state.lines = console_state.lines + 1ULL;
    return 0;
}

int console_session_note_key(void) {
    console_state.keystrokes = console_state.keystrokes + 1ULL;
    return 0;
}

int devreg_self_test(void) {
    struct console_session session;
    const struct devreg_entry *entry;
    devreg_init();
    if (devreg_count() < 2U) {
        return -1;
    }
    if (devreg_open("console") != 0 || devreg_note_write("console", 8ULL) != 0) {
        return -1;
    }
    entry = devreg_get(0);
    if (!entry || entry->opens == 0ULL) {
        return -1;
    }
    (void)console_session_note_key();
    (void)console_session_note_line();
    console_session_get(&session);
    if (session.keystrokes == 0ULL || session.lines == 0ULL) {
        return -1;
    }
    return 0;
}
