#include "internal.h"

int flush_redirected_output(enum redirect_mode mode, const char *target_file) {
    if (mode == REDIRECT_NONE) {
        return 0;
    }
    if (!vfs_is_mounted() || target_file[0] == '\0') {
        console_puts("Redirection failed: ");
        console_puts(target_file);
        console_puts("\n");
        return -1;
    }
    int rc = 0;
    if (mode == REDIRECT_APPEND) {
        rc = vfs_append_file(target_file, capture_buffer, capture_length);
    } else {
        rc = vfs_write_file(target_file, capture_buffer, capture_length);
    }
    if (rc != 0) {
        console_puts("Redirection write failed: ");
        console_puts(target_file);
        console_puts("\n");
        return -1;
    }
    return 0;
}

int execute_pipeline_stage(const char *stage_expr) {
    char segs[4][SHELL_STAGE_MAX];
    size_t seg_count = 0;
    const char *p = stage_expr;

    while (*p != '\0' && seg_count < 4U) {
        while (*p == ' ') {
            p++;
        }
        size_t slen = 0;
        const char *seg_start = p;
        while (*p != '\0' && !(*p == '|' && char_is_syntax(seg_start, (size_t)(p - seg_start)))) {
            if (slen + 1U < SHELL_STAGE_MAX) {
                segs[seg_count][slen++] = *p;
            }
            p++;
        }
        while (slen > 0 && segs[seg_count][slen - 1U] == ' ') {
            slen--;
        }
        segs[seg_count][slen] = '\0';
        seg_count++;
        if (*p == '|') {
            p++;
        }
    }

    int last_status = 0;
    pipe_input_active = 0;
    pipe_input_length = 0;
    pipe_input_buffer[0] = '\0';

    for (size_t s = 0; s < seg_count; s++) {
        char pure_cmd[SHELL_STAGE_MAX];
        char redir_file[VFS_PATH_MAX];
        enum redirect_mode rmode = REDIRECT_NONE;
        split_redirection(segs[s], pure_cmd, sizeof(pure_cmd), &rmode, redir_file, sizeof(redir_file));

        int has_next_pipe = ((s + 1U) < seg_count) ? 1 : 0;
        if (has_next_pipe || rmode != REDIRECT_NONE) {
            capture_buffer[0] = '\0';
            capture_length = 0;
            capture_active = 1;
            int cmd_status = execute_single_command(pure_cmd);
            capture_active = 0;

            if (cmd_status != 0) {
                last_status = cmd_status;
                break;
            }
            if (rmode != REDIRECT_NONE) {
                last_status = flush_redirected_output(rmode, redir_file);
                if (last_status != 0) {
                    break;
                }
            }
            if (has_next_pipe) {
                copy_str(pipe_input_buffer, capture_buffer, sizeof(pipe_input_buffer));
                pipe_input_length = str_len(pipe_input_buffer);
                pipe_input_active = 1;
            } else {
                pipe_input_active = 0;
                pipe_input_length = 0;
                pipe_input_buffer[0] = '\0';
            }
        } else {
            plain_output = pipe_input_active ? 1 : 0;
            last_status = execute_single_command(pure_cmd);
            plain_output = 0;
            pipe_input_active = 0;
            pipe_input_length = 0;
            pipe_input_buffer[0] = '\0';
        }
    }

    pipe_input_active = 0;
    pipe_input_length = 0;
    pipe_input_buffer[0] = '\0';
    return last_status;
}

int shell_execute_line(const char *line) {
    int shell_locked = 0;
    if (!smp_dispatch_active()) {
        spinlock_acquire(&shell_lock);
        shell_locked = 1;
    }
    if (line == 0 || *line == '\0') {
        if (shell_locked) {
            spinlock_release(&shell_lock);
        }
        return 0;
    }

    char expanded[SHELL_LINE_MAX];
    expand_vars(line, expanded, sizeof(expanded));

    char globbed[SHELL_LINE_MAX];
    expand_globs_in_line(expanded, globbed, sizeof(globbed));
    record_history(globbed);
    (void)job_notify_exits();

    char stage[SHELL_STAGE_MAX];
    enum chain_op op = CHAIN_END;
    const char *cursor = globbed;
    int last_status = 0;
    int skip_next_if_and = 0;

    while (*cursor != '\0') {
        cursor = next_chain_stage(cursor, stage, sizeof(stage), &op);
        if (stage[0] == '\0') {
            if (op == CHAIN_END) {
                break;
            }
            continue;
        }

        if (!skip_next_if_and) {
            if (strip_job_background(stage)) {
                int job_id = job_launch(stage, 1U);
                const struct job_record *entry = job_id > 0 ? job_find((uint32_t)job_id) : 0;
                last_status = job_id < 1 ? 1 : 0;
                shell_emit_raw_puts("[");
                bound64_put_dec(job_id < 0 ? 0ULL : (uint64_t)job_id);
                shell_emit_raw_puts("] pid=");
                bound64_put_dec(entry ? (uint64_t)entry->pid : 0ULL);
                shell_emit_raw_putc('\n');
            } else {
                last_status = execute_pipeline_stage(stage);
            }
        } else {
            skip_next_if_and = 0;
        }

        if (op == CHAIN_AND && last_status != 0) {
            skip_next_if_and = 1;
        } else if (op == CHAIN_SEQ) {
            skip_next_if_and = 0;
        }
    }

    shell_last_status = last_status;
    if (shell_locked) {
        spinlock_release(&shell_lock);
    }
    return last_status;
}
