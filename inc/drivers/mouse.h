#ifndef MOUSE_H
#define MOUSE_H

#include "lib/stdint.h"

typedef struct {
    int16_t dx;
    int16_t dy;
    uint8_t button;
} mouse_event_t;

void mouse_init(void);
void mouse_handler(void);

#endif
