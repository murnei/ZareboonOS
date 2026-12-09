#include "lib/stdint.h"
#include "drivers/rtc.h"
#include "time.h"
#include "io.h"

void get_time(struct time_now* t) {
    outb(0x70, 0x00);
    t->seconds = bcd_to_bin(inb(0x71));
    outb(0x70, 0x02);
    t->minutes = bcd_to_bin(inb(0x71));
    outb(0x70, 0x04);
    t->hours = bcd_to_bin(inb(0x71));
}

