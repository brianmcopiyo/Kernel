#ifndef DRIVERS_NET_E1000_H
#define DRIVERS_NET_E1000_H

#include <stddef.h>
#include <stdint.h>

int e1000_init(void);
int e1000_ready(void);
int e1000_send(const void *frame, size_t len);
int e1000_recv(void *frame, size_t cap, size_t *out_len);
void e1000_get_mac(uint8_t mac[6]);

#endif
