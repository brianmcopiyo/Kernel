#include "internal.h"

int load_text_input(const char *path, char *buf, size_t cap, size_t *out_len) {
    if (path == 0 || path[0] == '\0') {
        if (!pipe_input_active) {
            return -1;
        }
        size_t n = pipe_input_length;
        if (n + 1U > cap) {
            n = cap - 1U;
        }
        for (size_t i = 0; i < n; i++) {
            buf[i] = pipe_input_buffer[i];
        }
        buf[n] = '\0';
        *out_len = n;
        return 0;
    }
    if (!vfs_is_mounted()) {
        shell_emit_puts("Filesystem not mounted.\n");
        return -1;
    }
    size_t read_bytes = 0;
    if (vfs_read_file(path, buf, cap - 1U, &read_bytes) != 0) {
        shell_emit_puts("File not found: ");
        shell_emit_puts(path);
        shell_emit_puts("\n");
        return -1;
    }
    buf[read_bytes] = '\0';
    *out_len = read_bytes;
    return 0;
}

void emit_text_line(const char *start, size_t len) {
    for (size_t i = 0; i < len; i++) {
        shell_emit_putc(start[i]);
    }
    if (len == 0 || start[len - 1U] != '\n') {
        shell_emit_putc('\n');
    }
}

int run_grep(const char *arg) {
    char token[SHELL_LINE_MAX];
    char pattern[SHELL_LINE_MAX];
    char path[VFS_PATH_MAX];
    int ignore_case = 0;
    int show_numbers = 0;
    int have_pattern = 0;
    const char *cur = arg;
    pattern[0] = '\0';
    path[0] = '\0';

    while (*cur != '\0') {
        cur = next_token(cur, token, sizeof(token));
        if (token[0] == '\0') {
            break;
        }
        if (!have_pattern && str_equals(token, "-i")) {
            ignore_case = 1;
            continue;
        }
        if (!have_pattern && str_equals(token, "-n")) {
            show_numbers = 1;
            continue;
        }
        if (!have_pattern) {
            copy_str(pattern, token, sizeof(pattern));
            have_pattern = 1;
            continue;
        }
        if (path[0] == '\0') {
            copy_str(path, token, sizeof(path));
            continue;
        }
        shell_emit_puts("Usage: grep [-i] [-n] <pattern> [filename]\n");
        return -1;
    }

    if (!have_pattern || pattern[0] == '\0') {
        shell_emit_puts("Usage: grep [-i] [-n] <pattern> [filename]\n");
        return -1;
    }
    if (path[0] == '\0' && !pipe_input_active) {
        shell_emit_puts("Usage: grep [-i] [-n] <pattern> [filename]\n");
        return -1;
    }

    char buf[SHELL_CAT_BUF_MAX];
    size_t len = 0;
    if (load_text_input(path, buf, sizeof(buf), &len) != 0) {
        return -1;
    }

    size_t start = 0;
    size_t line_no = 0;
    for (size_t i = 0; i <= len; i++) {
        if (i == len || buf[i] == '\n') {
            if (i == len && start == len) {
                break;
            }
            line_no++;
            char line[SHELL_CAT_BUF_MAX];
            size_t llen = i - start;
            if (llen + 1U > sizeof(line)) {
                llen = sizeof(line) - 1U;
            }
            for (size_t k = 0; k < llen; k++) {
                line[k] = buf[start + k];
            }
            line[llen] = '\0';
            int matched = ignore_case ? str_contains_icase(line, pattern) : str_contains(line, pattern);
            if (matched) {
                if (show_numbers) {
                    shell_emit_flag_dec(line_no);
                    shell_emit_flag_putc(':');
                }
                emit_text_line(buf + start, (i < len) ? (llen + 1U) : llen);
            }
            start = i + 1U;
            if (i == len) {
                break;
            }
        }
    }
    return 0;
}

int parse_line_count_args(const char *arg, size_t *out_count, char *out_path, size_t path_cap, const char *usage) {
    *out_count = 10U;
    out_path[0] = '\0';
    char tok[SHELL_LINE_MAX];
    const char *cur = arg;
    while (*cur != '\0') {
        cur = next_token(cur, tok, sizeof(tok));
        if (tok[0] == '\0') {
            break;
        }
        if (str_equals(tok, "-n")) {
            char count_tok[32];
            cur = next_token(cur, count_tok, sizeof(count_tok));
            if (parse_size_dec(count_tok, out_count) != 0) {
                shell_emit_puts(usage);
                return -1;
            }
        } else if (str_starts_with(tok, "-n") && tok[2] != '\0') {
            if (parse_size_dec(tok + 2, out_count) != 0) {
                shell_emit_puts(usage);
                return -1;
            }
        } else if (out_path[0] == '\0') {
            copy_str(out_path, tok, path_cap);
        } else {
            shell_emit_puts(usage);
            return -1;
        }
    }
    return 0;
}

int run_head(const char *arg) {
    size_t count = 10U;
    char path[VFS_PATH_MAX];
    if (parse_line_count_args(arg, &count, path, sizeof(path), "Usage: head [-n <count>] [filename]\n") != 0) {
        return -1;
    }
    if (path[0] == '\0' && !pipe_input_active) {
        shell_emit_puts("Usage: head [-n <count>] [filename]\n");
        return -1;
    }

    char buf[SHELL_CAT_BUF_MAX];
    size_t len = 0;
    if (load_text_input(path, buf, sizeof(buf), &len) != 0) {
        return -1;
    }

    size_t printed = 0;
    size_t start = 0;
    for (size_t i = 0; i <= len && printed < count; i++) {
        if (i == len || buf[i] == '\n') {
            if (i == len && start == len) {
                break;
            }
            size_t llen = i - start;
            emit_text_line(buf + start, (i < len) ? (llen + 1U) : llen);
            printed++;
            start = i + 1U;
            if (i == len) {
                break;
            }
        }
    }
    return 0;
}

int run_tail(const char *arg) {
    size_t count = 10U;
    char path[VFS_PATH_MAX];
    if (parse_line_count_args(arg, &count, path, sizeof(path), "Usage: tail [-n <count>] [filename]\n") != 0) {
        return -1;
    }
    if (path[0] == '\0' && !pipe_input_active) {
        shell_emit_puts("Usage: tail [-n <count>] [filename]\n");
        return -1;
    }

    char buf[SHELL_CAT_BUF_MAX];
    size_t len = 0;
    if (load_text_input(path, buf, sizeof(buf), &len) != 0) {
        return -1;
    }

    size_t line_count = 0;
    size_t start = 0;
    for (size_t i = 0; i <= len; i++) {
        if (i == len || buf[i] == '\n') {
            if (i == len && start == len) {
                break;
            }
            line_count++;
            start = i + 1U;
            if (i == len) {
                break;
            }
        }
    }

    size_t skip = (line_count > count) ? (line_count - count) : 0;
    size_t seen = 0;
    start = 0;
    for (size_t i = 0; i <= len; i++) {
        if (i == len || buf[i] == '\n') {
            if (i == len && start == len) {
                break;
            }
            if (seen >= skip) {
                size_t llen = i - start;
                emit_text_line(buf + start, (i < len) ? (llen + 1U) : llen);
            }
            seen++;
            start = i + 1U;
            if (i == len) {
                break;
            }
        }
    }
    return 0;
}

int run_wc(const char *arg) {
    char path[VFS_PATH_MAX];
    (void)next_token(arg, path, sizeof(path));
    if (path[0] == '\0' && !pipe_input_active) {
        shell_emit_puts("Usage: wc [filename]\n");
        return -1;
    }

    char buf[SHELL_CAT_BUF_MAX];
    size_t len = 0;
    if (load_text_input(path, buf, sizeof(buf), &len) != 0) {
        return -1;
    }

    size_t lines = 0;
    size_t words = 0;
    int in_word = 0;
    for (size_t i = 0; i < len; i++) {
        if (buf[i] == '\n') {
            lines++;
        }
        if (buf[i] == ' ' || buf[i] == '\t' || buf[i] == '\n' || buf[i] == '\r') {
            in_word = 0;
        } else if (!in_word) {
            in_word = 1;
            words++;
        }
    }
    if (len > 0 && buf[len - 1U] != '\n') {
        lines++;
    }

    shell_emit_flag_puts("lines=");
    shell_emit_put_dec(lines);
    shell_emit_flag_puts(" words=");
    shell_emit_put_dec(words);
    shell_emit_flag_puts(" bytes=");
    shell_emit_put_dec(len);
    if (path[0] != '\0') {
        shell_emit_puts(" ");
        shell_emit_puts(path);
    }
    shell_emit_puts("\n");
    return 0;
}

size_t collect_text_lines(const char *buf, size_t len, char lines[][SHELL_TEXT_LINE_MAX], size_t max_lines) {
    size_t count = 0;
    size_t start = 0;
    for (size_t i = 0; i <= len && count < max_lines; i++) {
        if (i == len || buf[i] == '\n') {
            if (i == len && start == len) {
                break;
            }
            size_t llen = i - start;
            if (llen + 1U > SHELL_TEXT_LINE_MAX) {
                llen = SHELL_TEXT_LINE_MAX - 1U;
            }
            for (size_t k = 0; k < llen; k++) {
                lines[count][k] = buf[start + k];
            }
            lines[count][llen] = '\0';
            count++;
            start = i + 1U;
            if (i == len) {
                break;
            }
        }
    }
    return count;
}

int run_sort(const char *arg) {
    char token[SHELL_LINE_MAX];
    char path[VFS_PATH_MAX];
    int reverse = 0;
    const char *cur = arg;
    path[0] = '\0';

    while (*cur != '\0') {
        cur = next_token(cur, token, sizeof(token));
        if (token[0] == '\0') {
            break;
        }
        if (str_equals(token, "-r")) {
            reverse = 1;
            continue;
        }
        if (path[0] == '\0') {
            copy_str(path, token, sizeof(path));
            continue;
        }
        shell_emit_puts("Usage: sort [-r] [filename]\n");
        return -1;
    }

    if (path[0] == '\0' && !pipe_input_active) {
        shell_emit_puts("Usage: sort [-r] [filename]\n");
        return -1;
    }

    char buf[SHELL_CAT_BUF_MAX];
    size_t len = 0;
    if (load_text_input(path, buf, sizeof(buf), &len) != 0) {
        return -1;
    }

    static char lines[SHELL_TEXT_LINES_MAX][SHELL_TEXT_LINE_MAX];
    size_t count = collect_text_lines(buf, len, lines, SHELL_TEXT_LINES_MAX);

    for (size_t i = 0; i < count; i++) {
        for (size_t j = i + 1U; j < count; j++) {
            int greater = str_greater_ascii(lines[i], lines[j]);
            int less = str_greater_ascii(lines[j], lines[i]);
            if ((!reverse && greater) || (reverse && less)) {
                char tmp[SHELL_TEXT_LINE_MAX];
                copy_str(tmp, lines[i], sizeof(tmp));
                copy_str(lines[i], lines[j], SHELL_TEXT_LINE_MAX);
                copy_str(lines[j], tmp, SHELL_TEXT_LINE_MAX);
            }
        }
    }

    for (size_t i = 0; i < count; i++) {
        shell_emit_puts(lines[i]);
        shell_emit_putc('\n');
    }
    return 0;
}

int run_uniq(const char *arg) {
    char token[SHELL_LINE_MAX];
    char path[VFS_PATH_MAX];
    int show_count = 0;
    const char *cur = arg;
    path[0] = '\0';

    while (*cur != '\0') {
        cur = next_token(cur, token, sizeof(token));
        if (token[0] == '\0') {
            break;
        }
        if (str_equals(token, "-c")) {
            show_count = 1;
            continue;
        }
        if (path[0] == '\0') {
            copy_str(path, token, sizeof(path));
            continue;
        }
        shell_emit_puts("Usage: uniq [-c] [filename]\n");
        return -1;
    }

    if (path[0] == '\0' && !pipe_input_active) {
        shell_emit_puts("Usage: uniq [-c] [filename]\n");
        return -1;
    }

    char buf[SHELL_CAT_BUF_MAX];
    size_t len = 0;
    if (load_text_input(path, buf, sizeof(buf), &len) != 0) {
        return -1;
    }

    static char lines[SHELL_TEXT_LINES_MAX][SHELL_TEXT_LINE_MAX];
    size_t count = collect_text_lines(buf, len, lines, SHELL_TEXT_LINES_MAX);
    size_t i = 0;
    while (i < count) {
        size_t run = 1;
        while (i + run < count && str_equals(lines[i], lines[i + run])) {
            run++;
        }
        if (show_count) {
            shell_emit_flag_dec(run);
            shell_emit_flag_putc(' ');
        }
        shell_emit_puts(lines[i]);
        shell_emit_putc('\n');
        i += run;
    }
    return 0;
}
