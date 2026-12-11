#ifndef BOOT_REQUESTS_H
#define BOOT_REQUESTS_H

#include <stdint.h>
#include "limine.h"

extern volatile uint64_t limine_base_revision[];
extern volatile struct limine_framebuffer_request framebuffer_request;
extern volatile struct limine_memmap_request memmap_request;
extern volatile struct limine_hhdm_request hhdm_request;
extern volatile struct limine_mp_request smp_request;

#endif
