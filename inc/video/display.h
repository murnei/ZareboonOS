#ifndef DISPLAY_H
#define DISPLAY_H

#include "lib/stdint.h"

typedef enum {
    DISPLAY_TEXT,
    DISPLAY_GRAPHICS
} display_mode_t;

bool display_open(uint32_t width, uint32_t height);
bool display_close(void);
bool display_active(void);
display_mode_t display_mode(void);

void display_mark_dirty(uint32_t top, uint32_t bottom);
void display_pixel(uint32_t x, uint32_t y, uint32_t color);
void display_fill(uint32_t x, uint32_t y, uint32_t width, uint32_t height, uint32_t color);
void display_present(void);
uint32_t display_get_pixel(int32_t x, int32_t y);

void console_suspend(void);
void console_resume(void);

void* get_backbuffer(void);

#endif
