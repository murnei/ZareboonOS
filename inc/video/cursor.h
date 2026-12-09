#ifndef CURSOR_H
#define CURSOR_H

#include "lib/stdint.h"

void move_cursor(int16_t x, int16_t y);
void set_cursor(int16_t x, int16_t y);
int16_t get_cursor_x(void);
int16_t get_cursor_y(void);
int16_t get_raw_cursor_x(void);
int16_t get_raw_cursor_y(void);
void erase_cursor(void);
void update_cursor(void);
void show_cursor(void);
void hide_cursor(void);

#endif
