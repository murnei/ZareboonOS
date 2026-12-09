#include "lib/stdint.h"
#include "lib/stdlib.h"
#include "io.h"

#define RAM_HEAP  0x01000000
#define HEAP_SIZE 0x20000000

static block_header_t* free_list = NULL;
static int random_seed = 3456289123U;
static uint32_t next = 1;

void heap_init(void) {
    block_header_t* first_block = (block_header_t*)RAM_HEAP;

    first_block->size = HEAP_SIZE - sizeof(block_header_t);
    first_block->size &= ~1;
    first_block->next = NULL;
    free_list = first_block;
}

void* kmalloc(uint32_t size) {
    if (size == 0) return NULL;

    cli();

    void* result = NULL;
    uint32_t aligned_size = (size + 3) & ~3;
    block_header_t* curr = free_list;

    while (curr != NULL) {
        if ((curr->size & 1) == 0 && (curr->size & ~1) >= aligned_size) {
            uint32_t real_size = curr->size & ~1;

            if (real_size >= aligned_size + sizeof(block_header_t) + 4) {
                uint32_t new_block_addr = (uint32_t)curr + sizeof(block_header_t) + aligned_size;
                block_header_t* new_block = (block_header_t*)new_block_addr;

                new_block->size = real_size - aligned_size - sizeof(block_header_t);
                new_block->size &= ~1;
                new_block->next = curr->next;

                curr->size = aligned_size;
                curr->next = new_block;
            } else {
                curr->size = real_size;
            }

            curr->size |= 1;
            result = (void*)(curr + 1);
            goto out;
        }

        curr = curr->next;
    }

out:
    sti();
    return result;
}

void kfree(void* ptr) {
    if (ptr == NULL) return;

    uint32_t flags;
    asm("pushfl; popl %0; cli" : "=r"(flags) :: "memory");

    block_header_t* header = (block_header_t*)ptr - 1;
    header->size &= ~1;

    block_header_t* curr = free_list;
    while (curr != NULL && curr->next != NULL) {
        bool curr_free = (curr->size & 1) == 0;
        bool next_free = (curr->next->size & 1) == 0;
        uint32_t curr_end = (uint32_t)curr + sizeof(block_header_t) + (curr->size & ~1);

        if (curr_free && next_free && curr_end == (uint32_t)curr->next) {
            curr->size = (curr->size & ~1) + sizeof(block_header_t) + (curr->next->size & ~1);
            curr->next = curr->next->next;
        } else {
            curr = curr->next;
        }
    }

    if (flags & (1 << 9)) {
        asm("sti" ::: "memory");
    }
}

static void srand(void) {
    next = random_seed;
}

int getrand(int min, int max) {
    next = next * 1103515245 + 12345;
    uint32_t range = (uint32_t)(max - min + 1);
    return min + (int)(next%range);
}

uint32_t atoi(const char* str) {
    uint32_t res = 0;

    while (*str >= '0' && *str <= '9') {
        res = res * 10 + (*str - '0');
        str++;
    }

    return res;
}
