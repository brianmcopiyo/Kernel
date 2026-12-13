#ifndef CORE_TERMHELP_H
#define CORE_TERMHELP_H

void termhelp_init(void);
const char *termhelp_lookup(const char *name);
int termhelp_self_test(void);

#endif
