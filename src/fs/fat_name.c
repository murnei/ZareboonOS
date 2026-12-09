#include "fs/fat_name.h"

void format_fat_name(const char* user_name, uint8_t out[11]) {
    for (int i = 0; i < 11; i++) out[i] = ' ';

    if (user_name[0] == '.' && user_name[1] == '\0') {
        out[0] = '.';
        return;
    }
    if (user_name[0] == '.' && user_name[1] == '.' && user_name[2] == '\0') {
        out[0] = '.';
        out[1] = '.';
        return;
    }

    int i = 0, j = 0;
    while (user_name[i] != '\0' && user_name[i] != '.' && j < 8) {
        uint8_t c = (uint8_t)user_name[i];
        if (c >= 'a' && c <= 'z') c -= 32;
        out[j++] = c;
        i++;
    }
    while (user_name[i] != '\0' && user_name[i] != '.') i++;

    if (user_name[i] == '.') {
        i++;
        int k = 8;
        while (user_name[i] != '\0' && k < 11) {
            uint8_t c = (uint8_t)user_name[i];
            if (c >= 'a' && c <= 'z') c -= 32;
            out[k++] = c;
            i++;
        }
    }
}

bool fat_name_equal(const uint8_t* raw11, const uint8_t formatted[11]) {
    for (int n = 0; n < 11; n++) {
        if (raw11[n] != formatted[n]) return false;
    }
    return true;
}
