#ifndef CONSOLE_H
#define CONSOLE_H

#include "lib/stdint.h"
#include "video/cursor.h"
#include "video/video.h"

#define FONT_WIDTH  8
#define FONT_HEIGHT 8
#define CONSOLE_COLS (SCREEN_WIDTH / FONT_WIDTH)
#define CONSOLE_ROWS (SCREEN_HEIGHT / FONT_HEIGHT)

uint8_t get_font_scale(void);
void set_font_scale(uint8_t scale);

void draw_char(uint16_t start_x, uint16_t start_y, uint8_t c, uint32_t color);
void new_line(void);
void print_char(uint8_t ch, uint32_t color);
void draw_black_square(uint16_t x, uint16_t y, uint32_t color);
void clear(uint32_t color);

#endif
