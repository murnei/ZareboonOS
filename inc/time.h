#ifndef TIME_H
#define TIME_H

#include "lib/stdint.h"

struct time_now {
    uint8_t seconds;
    uint8_t minutes;
    uint8_t hours;
};

uint32_t get_uptime(void);
uint32_t get_ticks(void);
void sleep(uint32_t ms);
void print_format_time(void);

#endif
