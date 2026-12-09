#ifndef IO_H
#define IO_H

#include "lib/stdint.h"

#define asm(...) __asm__ volatile(__VA_ARGS__)

static inline uint8_t inb(uint16_t port) {
    uint8_t ret;
    asm("inb %w1, %b0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static inline void outb(uint16_t port, uint8_t val) {
    asm("outb %b0, %w1" : : "a"(val), "Nd"(port));
}

static inline uint16_t inw(uint16_t port) {
    uint16_t data;
    asm("inw %1, %0" : "=a"(data) : "Nd"(port));
    return data;
}

static inline void cli(void) {
    asm("cli" ::: "memory");
}

static inline void sti(void) {
    asm("sti");
}

static inline void hlt(void) {
    asm("hlt");
}

#endif

