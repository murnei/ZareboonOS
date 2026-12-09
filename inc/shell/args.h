#ifndef ARGS_H
#define ARGS_H

#include "lib/stdint.h"

void args_set(const char* text);
const uint8_t* args_get(void);

#endif
