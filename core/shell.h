#ifndef CORE_SHELL_H
#define CORE_SHELL_H

void shell_init(void);
void shell_handle_char(char c);
int shell_execute_line(const char *line);

#endif
