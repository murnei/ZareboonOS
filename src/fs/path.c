#include "lib/stddef.h"
#include "lib/string.h"

void canonicalize_path(const char* base, const char* input, char* out, size_t max_len) {
    if (!out || max_len == 0) return;

    char combined[256];
    size_t pos = 0;

    if (input[0] == '/') {
        while (input[pos] && pos < sizeof(combined) - 1) {
            combined[pos] = input[pos];
            pos++;
        }
        combined[pos] = '\0';
    } else {
        const char* b = (base && base[0] != '\0') ? base : "/";
        while (*b && pos < sizeof(combined) - 1) {
            combined[pos++] = *b++;
        }
        if (pos > 0 && combined[pos - 1] != '/' && pos < sizeof(combined) - 1) {
            combined[pos++] = '/';
        }
        while (*input && pos < sizeof(combined) - 1) {
            combined[pos++] = *input++;
        }
        combined[pos] = '\0';
    }

    char stack[16][PATH_COMPONENT_SIZE];
    int depth = 0;
    size_t i = 0;

    while (combined[i] != '\0') {
        while (combined[i] == '/') i++;
        if (combined[i] == '\0') break;

        char comp[PATH_COMPONENT_SIZE];
        int c_len = 0;
        while (combined[i] != '\0' && combined[i] != '/') {
            if (c_len < PATH_COMPONENT_SIZE - 1) {
                comp[c_len++] = combined[i];
            }
            i++;
        }
        comp[c_len] = '\0';

        if (comp[0] == '.' && comp[1] == '\0') {
            continue;
        } else if (comp[0] == '.' && comp[1] == '.' && comp[2] == '\0') {
            if (depth > 0) {
                depth--;
            }
        } else {
            if (depth < 16) {
                strcpy(stack[depth], comp);
                depth++;
            }
        }
    }

    if (depth == 0) {
        if (max_len > 1) {
            out[0] = '/';
            out[1] = '\0';
        } else {
            out[0] = '\0';
        }
        return;
    }

    size_t out_idx = 0;
    for (int d = 0; d < depth; d++) {
        if (out_idx + 1 < max_len) {
            out[out_idx++] = '/';
        }
        const char* s = stack[d];
        while (*s && out_idx + 1 < max_len) {
            out[out_idx++] = *s++;
        }
    }
    out[out_idx] = '\0';
}
