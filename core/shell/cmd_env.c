#include "internal.h"

int run_repeat(const char *arg) {
    char tok[64];
    size_t count = 0;
    const char *cur = arg;

    while (*cur == ' ') {
        cur++;
    }
    if (!str_starts_with(cur, "--count=")) {
        shell_emit_puts("Usage: repeat --count=<n> <command>\n");
        return -1;
    }

    cur = next_token(cur, tok, sizeof(tok));
    if (parse_size_dec(tok + 8, &count) != 0 || count == 0 || count > 32U) {
        shell_emit_puts("Usage: repeat --count=<1..32> <command>\n");
        return -1;
    }

    while (*cur == ' ') {
        cur++;
    }
    if (*cur == '\0') {
        shell_emit_puts("Usage: repeat --count=<1..32> <command>\n");
        return -1;
    }

    int last_status = 0;
    for (size_t i = 0; i < count; i++) {
        last_status = shell_execute_line(cur);
    }
    return last_status;
}

int run_history(const char *arg) {
    char tok[32];
    const char *rest = next_token(arg, tok, sizeof(tok));
    if (tok[0] == '\0') {
        for (size_t i = 0; i < history_count; i++) {
            shell_emit_flag_dec(i + 1U);
            shell_emit_flag_puts(": ");
            shell_emit_puts(history_entries[i]);
            shell_emit_puts("\n");
        }
        return 0;
    }

    if (str_equals(tok, "run")) {
        char idx_tok[32];
        (void)next_token(rest, idx_tok, sizeof(idx_tok));
        size_t idx = 0;
        if (parse_size_dec(idx_tok, &idx) != 0 || idx == 0 || idx > history_count) {
            shell_emit_puts("Usage: history run <1..N>\n");
            return -1;
        }
        return shell_execute_line(history_entries[idx - 1U]);
    }

    shell_emit_puts("Usage: history [run <index>]\n");
    return -1;
}

int run_set(const char *arg) {
    char name[SHELL_ENV_NAME_MAX];
    const char *val = next_token(arg, name, sizeof(name));
    char value_buf[SHELL_ENV_VAL_MAX];
    unquote_text(val, value_buf, sizeof(value_buf));
    if (name[0] == '\0' || value_buf[0] == '\0') {
        shell_emit_puts("Usage: set <NAME> <VALUE>\n");
        return -1;
    }
    if (shell_set_var(name, value_buf) != 0) {
        shell_emit_puts("Set failed: ");
        shell_emit_puts(name);
        shell_emit_puts("\n");
        return -1;
    }
    shell_emit_puts(name);
    shell_emit_flag_puts("=");
    shell_emit_puts(value_buf);
    shell_emit_puts("\n");
    return 0;
}

int run_env(void) {
    for (size_t i = 0; i < SHELL_ENV_MAX; i++) {
        if (env_table[i].active) {
            shell_emit_puts("  ");
            shell_emit_puts(env_table[i].name);
            shell_emit_flag_puts("=");
            shell_emit_puts(env_table[i].value);
            shell_emit_puts("\n");
        }
    }
    return 0;
}

int run_alias(const char *arg) {
    while (*arg == ' ') {
        arg++;
    }
    if (*arg == '\0') {
        for (size_t i = 0; i < SHELL_ALIAS_MAX; i++) {
            if (alias_table[i].active) {
                shell_emit_puts("  ");
                shell_emit_puts(alias_table[i].name);
                shell_emit_flag_puts("=");
                shell_emit_puts(alias_table[i].expansion);
                shell_emit_puts("\n");
            }
        }
        return 0;
    }

    char name[SHELL_ALIAS_NAME_MAX];
    size_t nlen = 0;
    const char *p = arg;
    while (*p != '\0' && *p != '=' && *p != ' ') {
        if (nlen + 1U < sizeof(name)) {
            name[nlen++] = *p;
        }
        p++;
    }
    name[nlen] = '\0';

    const char *expansion = 0;
    if (*p == '=') {
        expansion = p + 1;
    } else {
        while (*p == ' ') {
            p++;
        }
        expansion = p;
    }

    if (name[0] == '\0' || expansion == 0 || *expansion == '\0') {
        shell_emit_puts("Usage: alias <name>=<command> or alias <name> <command>\n");
        return -1;
    }

    char expansion_buf[SHELL_ALIAS_VAL_MAX];
    unquote_text(expansion, expansion_buf, sizeof(expansion_buf));
    if (expansion_buf[0] == '\0') {
        shell_emit_puts("Usage: alias <name>=<command> or alias <name> <command>\n");
        return -1;
    }

    if (shell_set_alias(name, expansion_buf) != 0) {
        shell_emit_puts("Alias failed: ");
        shell_emit_puts(name);
        shell_emit_puts("\n");
        return -1;
    }

    (void)persist_aliases_to_vfs();
    shell_emit_flag_puts("alias ");
    shell_emit_puts(name);
    shell_emit_flag_puts("=");
    shell_emit_puts(expansion_buf);
    shell_emit_puts("\n");
    return 0;
}

int run_unalias(const char *arg) {
    char name[SHELL_ALIAS_NAME_MAX];
    (void)next_token(arg, name, sizeof(name));
    if (name[0] == '\0') {
        shell_emit_puts("Usage: unalias <name>\n");
        return -1;
    }
    if (shell_unset_alias(name) != 0) {
        shell_emit_puts("Alias not found: ");
        shell_emit_puts(name);
        shell_emit_puts("\n");
        return -1;
    }
    (void)persist_aliases_to_vfs();
    shell_emit_puts("Removed alias ");
    shell_emit_puts(name);
    shell_emit_puts("\n");
    return 0;
}

int shell_source_script(const char *path) {
    if (path == 0 || *path == '\0') {
        return -1;
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }
    if (script_depth >= SHELL_SCRIPT_DEPTH_MAX) {
        shell_emit_puts("Script nesting limit reached.\n");
        return -1;
    }

    char buf[SHELL_CAT_BUF_MAX];
    size_t read_bytes = 0;
    if (vfs_read_file(path, buf, SHELL_CAT_BUF_MAX - 1U, &read_bytes) != 0) {
        shell_emit_puts("Script not found: ");
        shell_emit_puts(path);
        shell_emit_puts("\n");
        return -1;
    }
    buf[read_bytes] = '\0';

    script_depth++;
    int last_status = 0;
    size_t i = 0;
    while (i < read_bytes) {
        char line[SHELL_LINE_MAX];
        size_t llen = 0;
        while (i < read_bytes && buf[i] != '\n' && buf[i] != '\r') {
            if (llen + 1U < sizeof(line)) {
                line[llen++] = buf[i];
            }
            i++;
        }
        while (i < read_bytes && (buf[i] == '\n' || buf[i] == '\r')) {
            i++;
        }
        line[llen] = '\0';

        const char *trimmed = line;
        while (*trimmed == ' ') {
            trimmed++;
        }
        if (*trimmed == '\0') {
            continue;
        }
        last_status = shell_execute_line(trimmed);
    }
    script_depth--;
    return last_status;
}

int run_source(const char *arg) {
    char path[VFS_PATH_MAX];
    (void)next_token(arg, path, sizeof(path));
    if (path[0] == '\0') {
        shell_emit_puts("Usage: source <script_path>\n");
        return -1;
    }
    return shell_source_script(path);
}
