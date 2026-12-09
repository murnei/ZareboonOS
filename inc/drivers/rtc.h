#ifndef RTC_H
#define RTC_H

#include "lib/stdint.h"
#include "time.h"

static inline uint8_t bcd_to_bin(uint8_t bcd) {
    return ((bcd & 0xF0) >> 4) * 10 + ((bcd & 0x0F));
}

void get_time(struct time_now* t);

#endif
