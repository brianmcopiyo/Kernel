#include "internal.h"

void print_prompt(void) {
    const char *user;
    const char *cwd;
    if (store_is_session_active()) {
        shell_set_color_role(COLOR_COMMAND);
        console_puts("store> ");
        shell_reset_color_role();
        return;
    }
    user = auth_current_user();
    if (user == 0 || user[0] == '\0') {
        user = "root";
    }
    cwd = vfs_is_mounted() ? vfs_getcwd() : "/";
    if (cwd == 0 || cwd[0] == '\0') {
        cwd = "/";
    }
    shell_set_color_role(COLOR_COMMAND);
    console_puts(user);
    console_puts("@kernel:");
    shell_set_color_role(COLOR_DATA);
    console_puts(cwd);
    shell_set_color_role(COLOR_FLAG);
    console_puts(auth_current_uid() == 0 ? "  #  " : "  $  ");
    shell_reset_color_role();
}

void redraw_input_line(unsigned int prev_len, unsigned int prev_cursor) {
    while (prev_cursor > 0U) {
        console_putc('\b');
        prev_cursor--;
    }
    {
        int in_cmd = 1;
        int in_quote = 0;
        for (unsigned int i = 0; i < line_length; i++) {
            char ch = line_buffer[i];
            if (in_quote) {
                shell_set_color_role(COLOR_DATA);
                if (ch == '"' || ch == '\'') {
                    in_quote = 0;
                }
            } else if (ch == '"' || ch == '\'') {
                in_quote = 1;
                shell_set_color_role(COLOR_DATA);
            } else if (ch == ' ') {
                in_cmd = 0;
                shell_set_color_role(COLOR_DEFAULT);
            } else if (!in_cmd && ch == '-') {
                shell_set_color_role(COLOR_FLAG);
            } else if (in_cmd) {
                shell_set_color_role(COLOR_COMMAND);
            } else {
                shell_set_color_role(COLOR_DATA);
            }
            console_putc(ch);
        }
        shell_reset_color_role();
    }
    for (unsigned int i = line_length; i < prev_len; i++) {
        console_putc(' ');
    }
    for (unsigned int i = line_length; i < prev_len; i++) {
        console_putc('\b');
    }
    unsigned int tail = line_length;
    while (tail > cursor_pos) {
        console_putc('\b');
        tail--;
    }
}

void load_history_into_line(int idx) {
    unsigned int prev_len = line_length;
    unsigned int prev_cursor = cursor_pos;
    if (idx < 0 || (size_t)idx >= history_count) {
        line_buffer[0] = '\0';
        line_length = 0;
        cursor_pos = 0;
        history_nav_index = -1;
    } else {
        copy_str(line_buffer, history_entries[(size_t)idx], sizeof(line_buffer));
        line_length = (unsigned int)str_len(line_buffer);
        cursor_pos = line_length;
        history_nav_index = idx;
    }
    redraw_input_line(prev_len, prev_cursor);
}

void handle_tab_completion(void) {
    unsigned int seg_start = 0;
    for (unsigned int i = 0; i < cursor_pos; i++) {
        if (line_buffer[i] == ';' ||
            line_buffer[i] == '|' ||
            (line_buffer[i] == '&' && i + 1U < cursor_pos && line_buffer[i + 1U] == '&')) {
            seg_start = i + ((line_buffer[i] == '&') ? 2U : 1U);
        }
    }
    while (seg_start < cursor_pos && line_buffer[seg_start] == ' ') {
        seg_start++;
    }

    unsigned int tok_start = seg_start;
    for (unsigned int i = seg_start; i < cursor_pos; i++) {
        if (line_buffer[i] == ' ' || line_buffer[i] == '>') {
            tok_start = i + 1U;
        }
    }

    int completing_command = 1;
    for (unsigned int i = seg_start; i < tok_start; i++) {
        if (line_buffer[i] == ' ') {
            completing_command = 0;
            break;
        }
    }

    char prefix[SHELL_LINE_MAX];
    unsigned int plen = cursor_pos - tok_start;
    if (plen >= sizeof(prefix)) {
        plen = (unsigned int)(sizeof(prefix) - 1U);
    }
    for (unsigned int i = 0; i < plen; i++) {
        prefix[i] = line_buffer[tok_start + i];
    }
    prefix[plen] = '\0';

    const char *match = 0;
    size_t match_count = 0;
    int match_is_dir = 0;

    if (completing_command) {
        for (size_t i = 0; i < shell_command_count; i++) {
            if (str_starts_with(shell_command_names[i], prefix)) {
                match = shell_command_names[i];
                match_count++;
            }
        }
        for (size_t i = 0; i < SHELL_ALIAS_MAX; i++) {
            if (alias_table[i].active && str_starts_with(alias_table[i].name, prefix)) {
                match = alias_table[i].name;
                match_count++;
            }
        }
    } else if (vfs_is_mounted()) {
        static char candidate_names[VFS_MAX_ENTRIES][VFS_NAME_MAX];
        size_t count = vfs_entry_count();
        for (size_t i = 0; i < count && i < VFS_MAX_ENTRIES; i++) {
            struct vfs_file_info info;
            if (vfs_get_entry(i, &info) != 0) {
                continue;
            }
            if (str_starts_with(info.name, prefix)) {
                copy_str(candidate_names[match_count], info.name, sizeof(candidate_names[match_count]));
                match = candidate_names[match_count];
                match_is_dir = (info.type == VFS_TYPE_DIR) ? 1 : 0;
                match_count++;
            }
        }
    }

    if (match_count == 1U && match != 0) {
        size_t mlen = str_len(match);
        unsigned int prev_len = line_length;
        unsigned int prev_cursor = cursor_pos;

        char suffix_tail[SHELL_LINE_MAX];
        unsigned int tail_len = line_length - cursor_pos;
        for (unsigned int i = 0; i < tail_len; i++) {
            suffix_tail[i] = line_buffer[cursor_pos + i];
        }

        unsigned int pos = tok_start;
        for (size_t i = 0; i < mlen && pos + 1U < SHELL_LINE_MAX; i++) {
            line_buffer[pos++] = match[i];
        }
        if (completing_command && pos + 1U < SHELL_LINE_MAX) {
            line_buffer[pos++] = ' ';
        } else if (!completing_command && match_is_dir && pos + 1U < SHELL_LINE_MAX) {
            line_buffer[pos++] = '/';
        }

        unsigned int new_cursor = pos;
        for (unsigned int i = 0; i < tail_len && pos + 1U < SHELL_LINE_MAX; i++) {
            line_buffer[pos++] = suffix_tail[i];
        }
        line_buffer[pos] = '\0';
        line_length = pos;
        cursor_pos = new_cursor;
        redraw_input_line(prev_len, prev_cursor);
    }
}
