#ifndef SHELL_H
#define SHELL_H

#define LINE_CAPACITY 256

typedef struct {
    char command[LINE_CAPACITY];
    char arg[LINE_CAPACITY];
} parsed_command_t;

bool parse_command(const char* input, parsed_command_t* out);
void execute(const char* command, const char* arg);
void shell_main(void);

#endif
