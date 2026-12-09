#ifndef FAT_NAME_H
#define FAT_NAME_H

#include "lib/stdint.h"

void format_fat_name(const char* user_name, uint8_t out[11]);
bool fat_name_equal(const uint8_t* raw11, const uint8_t formatted[11]);

#endif
