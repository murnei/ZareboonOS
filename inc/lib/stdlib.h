#ifndef STDLIB_H
#define STDLIB_H

#include "lib/stdint.h"

typedef struct block_header {
    uint32_t size;
    struct block_header* next;
} block_header_t;

void heap_init();
void* kmalloc(uint32_t size);
void kfree(void* ptr);
int getrand(int min, int max);
uint32_t atoi(const char* str);

#endif
