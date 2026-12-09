#include "lib/stdint.h"
#include "fs/file.h"
#include "shell/shell.h"

#define CONTENT_SIZE 512

int execute_zash(const char* filename) {
    file_info_t info;
    int err = fs_find_file(filename, &info);
    if (err != FS_OK) {
        return err;
    }

    uint8_t content[CONTENT_SIZE];
    uint32_t total_read = fs_read_file(&info, content, sizeof(content) - 1);
    content[total_read] = '\0';

    parsed_command_t sub;
    uint32_t line_start = 0;

    for (uint32_t i = 0; i <= total_read; i++) {
        if (content[i] == '\n' || content[i] == '\0') {
            content[i] = '\0';
            if (i > line_start && content[i - 1] == '\r') {
                content[i - 1] = '\0';
            }

            for (uint32_t j = line_start; content[j] != '\0'; j++) {
                if (content[j] == '#') {
                    content[j] = '\0';
                    break;
                }
            }

            if (parse_command((const char*)&content[line_start], &sub)) {
                execute(sub.command, sub.arg);
            }
            line_start = i + 1;
        }
    }
    return 0;
}
