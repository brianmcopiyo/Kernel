#include "pit.h"
#include "io.h"
#include "pic.h"
#include "cpu.h"
#include "../../core/sched.h"

#define PIT_CHANNEL0_PORT 0x40U
#define PIT_COMMAND_PORT  0x43U
#define PIT_BASE_FREQ_HZ  1193182U
#define PIT_CMD_RATE_GEN  0x34U

static volatile uint64_t tick_count = 0;
static uint32_t pit_frequency_hz = 100U;

void pit_init(uint32_t frequency_hz) {
    if (frequency_hz == 0U) {
        frequency_hz = 100U;
    }
    pit_frequency_hz = frequency_hz;
    tick_count = 0;

    uint32_t divisor = PIT_BASE_FREQ_HZ / frequency_hz;
    if (divisor == 0U) {
        divisor = 1U;
    } else if (divisor > 0xFFFFU) {
        divisor = 0xFFFFU;
    }

    port_outb(PIT_COMMAND_PORT, PIT_CMD_RATE_GEN);
    port_outb(PIT_CHANNEL0_PORT, (uint8_t)(divisor & 0xFFU));
    port_outb(PIT_CHANNEL0_PORT, (uint8_t)((divisor >> 8) & 0xFFU));

    pic_clear_mask(PIT_IRQ);
}

void __attribute__((no_caller_saved_registers)) pit_handle_interrupt(void) {
    tick_count++;
    sched_on_tick();
    pic_send_eoi(PIT_IRQ);
}

uint64_t pit_get_ticks(void) {
    return tick_count;
}

uint32_t pit_get_frequency(void) {
    return pit_frequency_hz;
}

void pit_sleep_ticks(uint64_t ticks) {
    uint64_t target = tick_count + ticks;
    while (tick_count < target) {
        cpu_halt();
    }
}
