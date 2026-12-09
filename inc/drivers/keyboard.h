#ifndef KEYBOARD_H
#define KEYBOARD_H

#include "lib/stdint.h"

enum {
    KEY_UP = 0x80,
    KEY_DOWN = 0x81,
    KEY_LEFT = 0x82,
    KEY_RIGHT = 0x83,
    KEY_HOME = 0x84,
    KEY_END = 0x85,
    KEY_DELETE = 0x86
};

typedef struct {
    uint8_t code;
    uint8_t pressed;
    uint8_t extended;
} key_event_t;

bool keyboard_has_event(void);
bool keyboard_read_event(key_event_t* out);
void keyboard_clear_buffers(void);

bool keyboard_has_input(void);
char keyboard_read_char(void);
char scancode_to_ascii(uint8_t scancode);
void keyboard_handler_c(void);

#endif
