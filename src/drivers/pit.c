#include "io.h"

volatile uint32_t timer_ticks = 0;

void timer_handler_c(void) {
    timer_ticks++;

    outb(0x20, 0x20);
}

