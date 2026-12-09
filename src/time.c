#include "lib/stdio.h"
#include "lib/stdint.h"
#include "drivers/rtc.h"
#include "time.h"

#define TIMER_FREQUENCY 100

extern volatile uint32_t timer_ticks;

uint32_t get_uptime(void) {
    return timer_ticks / TIMER_FREQUENCY;
}

void sleep(const uint32_t ms) {
    if (ms == 0) return;
    uint32_t ticks_to_wait = (ms * TIMER_FREQUENCY) / 1000;

    if (ticks_to_wait == 0) ticks_to_wait = 1;

    uint32_t start_ticks = timer_ticks;

	while (1) {
        volatile uint32_t current_ticks = timer_ticks;
        if ((current_ticks - start_ticks) >= ticks_to_wait) {
            break;
        }
    }
}

uint32_t get_ticks(void) {
    return timer_ticks;
}

void print_format_time() {
    struct time_now now;
    get_time(&now);

    print("%02d:%02d:%02d", now.hours, now.minutes, now.seconds);
}
