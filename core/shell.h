#ifndef CORE_SHELL_H
#define CORE_SHELL_H

void shell_init(void);
void shell_handle_char(char c);
int shell_execute_line(const char *line);
int shell_set_var(const char *name, const char *value);
const char *shell_get_var(const char *name);
int shell_set_alias(const char *name, const char *expansion);
const char *shell_get_alias(const char *name);
int shell_source_script(const char *path);
void shell_emit_raw_putc(char c);
void shell_emit_raw_puts(const char *s);
void shell_emit_raw_put_dec(unsigned long long val);
int shell_is_capturing(void);

#endif
