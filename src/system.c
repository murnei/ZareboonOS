#include "io.h"

void system_shutdown(void) {
    __asm__ volatile("cli");

    for (;;) {
        __asm__ volatile("hlt");
    }
}

void system_reboot(void) {
    __asm__ volatile("cli");

    while (inb(0x64) & 0x02)
        ;

    outb(0x64, 0xFE);

    for (;;) {
        __asm__ volatile("hlt");
    }
}
