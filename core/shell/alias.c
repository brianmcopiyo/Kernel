#include "internal.h"

void resolve_alias_stage(const char *stage, char *out_cmd, size_t cap) {
    while (*stage == ' ') {
        stage++;
    }
    char first_tok[SHELL_ALIAS_NAME_MAX];
    size_t tlen = 0;
    const char *p = stage;
    while (*p != '\0' && *p != ' ') {
        if (tlen + 1U < sizeof(first_tok)) {
            first_tok[tlen++] = *p;
        }
        p++;
    }
    first_tok[tlen] = '\0';

    const char *expansion = shell_get_alias(first_tok);
    if (expansion == 0 || str_equals(first_tok, "unalias")) {
        copy_str(out_cmd, stage, cap);
        return;
    }

    size_t pos = 0;
    for (size_t i = 0; expansion[i] != '\0' && pos + 1U < cap; i++) {
        out_cmd[pos++] = expansion[i];
    }
    if (*p != '\0' && pos + 1U < cap) {
        out_cmd[pos++] = ' ';
        while (*p == ' ') {
            p++;
        }
        for (size_t i = 0; p[i] != '\0' && pos + 1U < cap; i++) {
            out_cmd[pos++] = p[i];
        }
    }
    out_cmd[pos] = '\0';
}
