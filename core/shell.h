#ifndef CORE_SHELL_H
#define CORE_SHELL_H

void shell_init(void);
void shell_handle_char(char c);
int shell_execute_line(const char *line);
int shell_set_var(const char *name, const char *value);
const char *shell_get_var(const char *name);

#endif
