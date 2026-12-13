#include "termhelp.h"

static int termhelp_eq(const char *a, const char *b) {
    unsigned int i = 0;
    if (!a || !b) {
        return 0;
    }
    while (a[i] && b[i]) {
        if (a[i] != b[i]) {
            return 0;
        }
        i++;
    }
    return a[i] == b[i];
}

void termhelp_init(void) {
}

const char *termhelp_lookup(const char *name) {
    if (!name || name[0] == '\0') {
        return "man <command>";
    }
    if (termhelp_eq(name, "mem") || termhelp_eq(name, "memory") || termhelp_eq(name, "meminfo")) {
        return "memory pools, regions, and memtest";
    }
    if (termhelp_eq(name, "term") || termhelp_eq(name, "con") || termhelp_eq(name, "klog")) {
        return "console, terminal, and kernel log views";
    }
    if (termhelp_eq(name, "top") || termhelp_eq(name, "cpuinfo") || termhelp_eq(name, "perf")) {
        return "scheduler, processor, and performance stats";
    }
    if (termhelp_eq(name, "theme") || termhelp_eq(name, "tty") || termhelp_eq(name, "split")) {
        return "sessions, panes, and color themes";
    }
    if (termhelp_eq(name, "gui") || termhelp_eq(name, "gpu")) {
        return "pixel desktop, terminal window, themes, and display adapters";
    }
    if (termhelp_eq(name, "help") || termhelp_eq(name, "man")) {
        return "command catalog and topic lookup";
    }
    return "no manual entry";
}

int termhelp_self_test(void) {
    const char *text;
    termhelp_init();
    text = termhelp_lookup("mem");
    if (!text || text[0] == '\0') {
        return -1;
    }
    if (termhelp_lookup("zzzz")[0] == '\0') {
        return -1;
    }
    return 0;
}
