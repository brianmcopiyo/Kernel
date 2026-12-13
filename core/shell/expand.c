#include "internal.h"

void expand_globs_in_line(const char *src, char *dst, size_t dst_cap) {
    if (dst_cap == 0) {
        return;
    }
    if (!vfs_is_mounted() || !has_wildcard(src)) {
        copy_str(dst, src, dst_cap);
        return;
    }

    size_t out_pos = 0;
    size_t i = 0;
    while (src[i] != '\0' && out_pos + 1U < dst_cap) {
        if (src[i] == ' ') {
            dst[out_pos++] = src[i++];
            continue;
        }

        char tok[SHELL_LINE_MAX];
        size_t tlen = 0;
        int quote = 0;
        while (src[i] != '\0') {
            if (quote == 0 && src[i] == ' ') {
                break;
            }
            if (quote == 0 && (src[i] == '\'' || src[i] == '"')) {
                quote = src[i];
            } else if (quote != 0 && src[i] == (char)quote) {
                quote = 0;
            }
            if (src[i] == '\\' && quote != '\'' && src[i + 1U] != '\0') {
                if (tlen + 1U < sizeof(tok)) {
                    tok[tlen++] = src[i];
                }
                i++;
            }
            if (tlen + 1U < sizeof(tok)) {
                tok[tlen++] = src[i];
            }
            i++;
        }
        tok[tlen] = '\0';

        if (!has_wildcard(tok) || token_has_quoting(tok)) {
            for (size_t k = 0; tok[k] != '\0' && out_pos + 1U < dst_cap; k++) {
                dst[out_pos++] = tok[k];
            }
            continue;
        }

        size_t entry_total = vfs_entry_count();
        size_t expanded_matches = 0;
        for (size_t e = 0; e < entry_total; e++) {
            struct vfs_file_info info;
            if (vfs_get_entry(e, &info) != 0) {
                continue;
            }
            if (wildcard_match(tok, info.name)) {
                if (expanded_matches > 0 && out_pos + 1U < dst_cap) {
                    dst[out_pos++] = ' ';
                }
                for (size_t k = 0; info.name[k] != '\0' && out_pos + 1U < dst_cap; k++) {
                    dst[out_pos++] = info.name[k];
                }
                expanded_matches++;
            }
        }

        if (expanded_matches == 0) {
            for (size_t k = 0; tok[k] != '\0' && out_pos + 1U < dst_cap; k++) {
                dst[out_pos++] = tok[k];
            }
        }
    }
    dst[out_pos] = '\0';
}

int is_var_char(char c) {
    return (c >= 'A' && c <= 'Z') ||
           (c >= 'a' && c <= 'z') ||
           (c >= '0' && c <= '9') ||
           c == '_';
}

int is_alias_char(char c) {
    return is_var_char(c) || c == '-';
}

int shell_set_var(const char *name, const char *value) {
    if (name == 0 || *name == '\0' || value == 0) {
        return -1;
    }
    for (size_t i = 0; name[i] != '\0'; i++) {
        if (!is_var_char(name[i]) || (i == 0 && name[i] >= '0' && name[i] <= '9')) {
            return -1;
        }
    }

    size_t free_idx = SHELL_ENV_MAX;
    for (size_t i = 0; i < SHELL_ENV_MAX; i++) {
        if (env_table[i].active && str_equals(env_table[i].name, name)) {
            copy_str(env_table[i].value, value, sizeof(env_table[i].value));
            return 0;
        }
        if (!env_table[i].active && free_idx == SHELL_ENV_MAX) {
            free_idx = i;
        }
    }

    if (free_idx == SHELL_ENV_MAX) {
        return -1;
    }

    copy_str(env_table[free_idx].name, name, sizeof(env_table[free_idx].name));
    copy_str(env_table[free_idx].value, value, sizeof(env_table[free_idx].value));
    env_table[free_idx].active = 1;
    return 0;
}

const char *shell_get_var(const char *name) {
    if (name == 0 || *name == '\0') {
        return 0;
    }
    for (size_t i = 0; i < SHELL_ENV_MAX; i++) {
        if (env_table[i].active && str_equals(env_table[i].name, name)) {
            return env_table[i].value;
        }
    }
    return 0;
}

int shell_set_alias(const char *name, const char *expansion) {
    if (name == 0 || *name == '\0' || expansion == 0 || *expansion == '\0') {
        return -1;
    }
    for (size_t i = 0; name[i] != '\0'; i++) {
        if (!is_alias_char(name[i])) {
            return -1;
        }
    }

    size_t free_idx = SHELL_ALIAS_MAX;
    for (size_t i = 0; i < SHELL_ALIAS_MAX; i++) {
        if (alias_table[i].active && str_equals(alias_table[i].name, name)) {
            copy_str(alias_table[i].expansion, expansion, sizeof(alias_table[i].expansion));
            return 0;
        }
        if (!alias_table[i].active && free_idx == SHELL_ALIAS_MAX) {
            free_idx = i;
        }
    }

    if (free_idx == SHELL_ALIAS_MAX) {
        return -1;
    }

    copy_str(alias_table[free_idx].name, name, sizeof(alias_table[free_idx].name));
    copy_str(alias_table[free_idx].expansion, expansion, sizeof(alias_table[free_idx].expansion));
    alias_table[free_idx].active = 1;
    return 0;
}

int shell_unset_alias(const char *name) {
    if (name == 0 || *name == '\0') {
        return -1;
    }
    for (size_t i = 0; i < SHELL_ALIAS_MAX; i++) {
        if (alias_table[i].active && str_equals(alias_table[i].name, name)) {
            alias_table[i].active = 0;
            alias_table[i].name[0] = '\0';
            alias_table[i].expansion[0] = '\0';
            return 0;
        }
    }
    return -1;
}

const char *shell_get_alias(const char *name) {
    if (name == 0 || *name == '\0') {
        return 0;
    }
    for (size_t i = 0; i < SHELL_ALIAS_MAX; i++) {
        if (alias_table[i].active && str_equals(alias_table[i].name, name)) {
            return alias_table[i].expansion;
        }
    }
    return 0;
}

int persist_aliases_to_vfs(void) {
    if (!vfs_is_mounted()) {
        return -1;
    }
    char out_buf[SHELL_CAT_BUF_MAX];
    size_t pos = 0;
    for (size_t i = 0; i < SHELL_ALIAS_MAX && pos + 8U < sizeof(out_buf); i++) {
        if (!alias_table[i].active) {
            continue;
        }
        const char *prefix = "alias ";
        for (size_t k = 0; prefix[k] != '\0' && pos + 1U < sizeof(out_buf); k++) {
            out_buf[pos++] = prefix[k];
        }
        for (size_t k = 0; alias_table[i].name[k] != '\0' && pos + 1U < sizeof(out_buf); k++) {
            out_buf[pos++] = alias_table[i].name[k];
        }
        if (pos + 1U < sizeof(out_buf)) {
            out_buf[pos++] = '=';
        }
        for (size_t k = 0; alias_table[i].expansion[k] != '\0' && pos + 1U < sizeof(out_buf); k++) {
            out_buf[pos++] = alias_table[i].expansion[k];
        }
        if (pos + 1U < sizeof(out_buf)) {
            out_buf[pos++] = '\n';
        }
    }
    out_buf[pos] = '\0';
    auth_begin_bypass();
    int rc = vfs_write_file(SHELL_ALIASES_FILE, out_buf, pos);
    auth_end_bypass();
    return rc;
}

void expand_vars(const char *src, char *dst, size_t dst_cap) {
    if (dst_cap == 0) {
        return;
    }
    size_t out_pos = 0;
    size_t i = 0;
    int quote = 0;
    while (src[i] != '\0' && out_pos + 1U < dst_cap) {
        char c = src[i];
        if (quote == 0 && (c == '\'' || c == '"')) {
            quote = c;
            dst[out_pos++] = src[i++];
            continue;
        }
        if (quote != 0 && c == (char)quote) {
            quote = 0;
            dst[out_pos++] = src[i++];
            continue;
        }
        if (c == '\\' && quote != '\'' && src[i + 1U] != '\0') {
            dst[out_pos++] = src[i++];
            if (out_pos + 1U < dst_cap) {
                dst[out_pos++] = src[i++];
            }
            continue;
        }
        if (quote != '\'' && src[i] == '$' && is_var_char(src[i + 1U])) {
            char var_name[SHELL_ENV_NAME_MAX];
            size_t vlen = 0;
            i++;
            while (is_var_char(src[i])) {
                if (vlen + 1U < sizeof(var_name)) {
                    var_name[vlen++] = src[i];
                }
                i++;
            }
            var_name[vlen] = '\0';

            const char *val = shell_get_var(var_name);
            if (val != 0) {
                for (size_t j = 0; val[j] != '\0' && out_pos + 1U < dst_cap; j++) {
                    dst[out_pos++] = val[j];
                }
            }
        } else {
            dst[out_pos++] = src[i++];
        }
    }
    dst[out_pos] = '\0';
}

void record_history(const char *cmd) {
    if (cmd == 0 || *cmd == '\0' || str_starts_with(cmd, "history")) {
        return;
    }
    if (history_count > 0 && str_equals(history_entries[history_count - 1U], cmd)) {
        return;
    }
    if (history_count < SHELL_HISTORY_MAX) {
        copy_str(history_entries[history_count++], cmd, SHELL_LINE_MAX);
        return;
    }
    for (size_t i = 0; i + 1U < SHELL_HISTORY_MAX; i++) {
        copy_str(history_entries[i], history_entries[i + 1U], SHELL_LINE_MAX);
    }
    copy_str(history_entries[SHELL_HISTORY_MAX - 1U], cmd, SHELL_LINE_MAX);
}

const char *next_token(const char *p, char *out_tok, size_t out_cap) {
    while (*p == ' ') {
        p++;
    }
    size_t len = 0;
    int quote = 0;
    while (*p != '\0') {
        if (quote == 0 && *p == ' ') {
            break;
        }
        if (quote == 0 && (*p == '\'' || *p == '"')) {
            quote = *p;
            p++;
            continue;
        }
        if (quote != 0 && *p == (char)quote) {
            quote = 0;
            p++;
            continue;
        }
        if (*p == '\\' && quote != '\'' && p[1] != '\0') {
            p++;
        }
        if (len + 1U < out_cap) {
            out_tok[len++] = *p;
        }
        p++;
    }
    out_tok[len] = '\0';
    while (*p == ' ') {
        p++;
    }
    return p;
}

int strip_job_background(char *stage) {
    size_t n;
    if (!stage) {
        return 0;
    }
    n = str_len(stage);
    while (n > 0 && stage[n - 1U] == ' ') {
        n = n - 1U;
        stage[n] = '\0';
    }
    if (n > 0 && stage[n - 1U] == '&' && (n < 2U || stage[n - 2U] != '&')) {
        n = n - 1U;
        stage[n] = '\0';
        while (n > 0 && stage[n - 1U] == ' ') {
            n = n - 1U;
            stage[n] = '\0';
        }
        return 1;
    }
    return 0;
}

const char *next_chain_stage(const char *cursor, char *out_stage, size_t cap, enum chain_op *out_op) {
    while (*cursor == ' ') {
        cursor++;
    }
    if (*cursor == '\0') {
        out_stage[0] = '\0';
        *out_op = CHAIN_END;
        return cursor;
    }

    size_t pos = 0;
    enum chain_op op = CHAIN_END;
    const char *stage_start = cursor;

    while (*cursor != '\0') {
        size_t index = (size_t)(cursor - stage_start);
        if (*cursor == ';' && char_is_syntax(stage_start, index)) {
            op = CHAIN_SEQ;
            cursor++;
            break;
        }
        if (cursor[0] == '&' && cursor[1] == '&' && char_is_syntax(stage_start, index)) {
            op = CHAIN_AND;
            cursor += 2;
            break;
        }
        if (pos + 1U < cap) {
            out_stage[pos++] = *cursor;
        }
        cursor++;
    }

    while (pos > 0 && out_stage[pos - 1U] == ' ') {
        pos--;
    }
    out_stage[pos] = '\0';
    *out_op = op;
    return cursor;
}

void split_redirection(const char *stage, char *out_cmd, size_t cmd_cap, enum redirect_mode *out_mode, char *out_file, size_t file_cap) {
    *out_mode = REDIRECT_NONE;
    out_file[0] = '\0';
    size_t len = str_len(stage);
    size_t redir_pos = len;
    enum redirect_mode mode = REDIRECT_NONE;

    for (size_t i = 0; i < len; i++) {
        if (stage[i] == '>' && char_is_syntax(stage, i)) {
            if (i + 1U < len && stage[i + 1U] == '>') {
                mode = REDIRECT_APPEND;
            } else {
                mode = REDIRECT_WRITE;
            }
            redir_pos = i;
            break;
        }
    }

    size_t cend = redir_pos;
    while (cend > 0 && stage[cend - 1U] == ' ') {
        cend--;
    }
    size_t ccopy = (cend + 1U < cmd_cap) ? cend : (cmd_cap - 1U);
    for (size_t i = 0; i < ccopy; i++) {
        out_cmd[i] = stage[i];
    }
    out_cmd[ccopy] = '\0';

    if (mode == REDIRECT_NONE) {
        return;
    }

    const char *fp = stage + redir_pos + ((mode == REDIRECT_APPEND) ? 2U : 1U);
    (void)next_token(fp, out_file, file_cap);
    if (out_file[0] != '\0') {
        *out_mode = mode;
    }
}
