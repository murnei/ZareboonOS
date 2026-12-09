#include "lib/stdio.h"
#include "lib/stdint.h"
#include "lib/string.h"
#include "lib/stdlib.h"
#include "lib/stddef.h"
#include "shell/args.h"
#include "shell/shell.h"
#include "shell/startup.h"
#include "shell/zh.h"
#include "drivers/keyboard.h"
#include "drivers/disk.h"
#include "drivers/mouse.h"
#include "video/console.h"
#include "video/video.h"
#include "video/cursor.h"
#include "video/display.h"
#include "fs/fs.h"
#include "fs/file.h"
#include "fs/fs_shell.h"
#include "fs/directory.h"
#include "interrupts/idt.h"
#include "loader.h"
#include "syscall.h"
#include "time.h"
#include "panic.h"
#include "system.h"
#include "io.h"

#define COMMAND_COUNT (sizeof(commands) / sizeof(commands[0]))
#define HISTORY_SIZE 16
#define PROMPT "\n>"
#define TEXT_COLOR rgb(255, 255, 255)
#define BACKGROUND_COLOR rgb(0, 0, 0)

static char path[256] = "/";
static bool console_suspended = false;

typedef void (*command_fn_t)(const char* arg);

typedef struct {
    const char* name;
    command_fn_t run;
} command_t;

typedef struct {
    uint8_t buf[LINE_CAPACITY];
    uint32_t length;
    uint32_t pos;
    uint32_t start_x;
    uint32_t start_y;

    uint8_t history[HISTORY_SIZE][LINE_CAPACITY];
    uint32_t hist_count;
    uint32_t hist_nav;
    uint8_t draft[LINE_CAPACITY];
} line_t;

static void system_init(void) {
    cli();
    init_idt();
    mouse_init();
    sti();
    init_stack_protector();
    disk_init();
    fs_init();
    heap_init();
    syscalls_init();
}

static bool parse_two_args(const char* arg, char* first, char* second, uint32_t max_len) {
    if (!arg || !first || !second || max_len == 0) return false;

    uint32_t i = 0;
    while (arg[i] == ' ') i++;
    if (arg[i] == '\0') return false;

    uint32_t f = 0;
    while (arg[i] != '\0' && arg[i] != ' ' && f < max_len - 1) {
        first[f++] = arg[i++];
    }
    first[f] = '\0';

    while (arg[i] == ' ') i++;
    if (arg[i] == '\0') return false;

    uint32_t s = 0;
    while (arg[i] != '\0' && arg[i] != ' ' && s < max_len - 1) {
        second[s++] = arg[i++];
    }
    second[s] = '\0';

    return true;
}

static bool resolve_error(int err) {
    switch(err) {
        case FS_OK:
            return true;
        case FS_ERR_NOFS:
            print("Filesystem Error: No Filesystem");
            break;
        case FS_ERR_EXISTS:
            print("Already exists");
            break;
        case FS_ERR_NOTFOUND:
            print("File not found");
            break;
        case FS_ERR_NOTDIR:
            print("Not a directory");
            break;
        case FS_ERR_NOTEMPTY:
            print("File not empty");
            break;
        case FS_ERR_NOSPACE:
            print("No space left on device");
            break;
        case FS_ERR_IO:
            print("I/O error");
            break;
        case FS_ERR_ISDIR:
            print("Is a directory");
            break;
        case FS_ERR_DIRFULL:
            print("Directory is full");
            break;
        case FS_NOT_READY:
            print("Filesystem error: Filesystem not ready");
            break;
    }

    return false;
}

void console_suspend(void) {
    console_suspended = true;
}

void console_resume(void) {
    console_suspended = false;
    clear(rgb(0, 0, 0));
    set_cursor(0, 0);
}

static void cmd_pwd(const char* arg) {
    (void)arg;
    print("%s/", path);
}

static void cmd_uptime(const char* arg) {
    (void)arg;
    print("Uptime: %u seconds", get_uptime());
}

static void cmd_filesize(const char* arg) {
    size_t size = 0;

    if (resolve_error(get_file_size(arg, &size))) {
        print("%u bytes", size);
    }
}

static void cmd_zash(const char* arg) {
    (void)arg;
    resolve_error(execute_zash(arg));
}

static void cmd_sleep(const char* arg) {
    print("\n");
    sleep(atoi(arg) * 1000);
}

static void cmd_shutdown(const char* arg) {
    print("System halted. You can turn off the computer now.\n");
    system_shutdown();
}

static void cmd_reboot(const char* arg) {
    system_reboot();
}

static void cmd_cd(const char* arg) {
    if (!arg) return;
    while (*arg == ' ') arg++;
    if (*arg == '\0') arg = "/";

    char full_path[256];
    canonicalize_path(path, arg, full_path, sizeof(full_path));

    int err = resolve_directory(full_path);
    if (resolve_error(err)) {
        strcpy(path, full_path);
    }
}

static void cmd_mkdir(const char* arg) {
    make_dir(arg);
}

static void cmd_mv(const char* arg) {
    char src[128];
    char dst[128];
    if (!parse_two_args(arg, src, dst, sizeof(src))) {
        print("Usage: mv <src> <dst>");
        return;
    }

    char full_src[256];
    char full_dst[256];
    canonicalize_path(path, src, full_src, sizeof(full_src));
    canonicalize_path(path, dst, full_dst, sizeof(full_dst));

    resolve_error(move_file(full_src, full_dst));
}

static void cmd_touch(const char* arg) {
    resolve_error(fs_create_file(arg));
}

static void cmd_cp(const char* arg) {
    char src[128];
    char dst[128];
    if (!parse_two_args(arg, src, dst, sizeof(src))) {
        print("Usage: cp <src> <dst>");
        return;
    }

    char full_src[256];
    char full_dst[256];
    canonicalize_path(path, src, full_src, sizeof(full_src));
    canonicalize_path(path, dst, full_dst, sizeof(full_dst));

    resolve_error(copy_file(full_src, full_dst));
}

static void cmd_rmdir(const char* arg) {
    remove_dir(arg);
}

static void cmd_rm(const char* arg) {
    resolve_error(remove_file(arg));
}

static void cmd_cat(const char* arg) {
    resolve_error(fs_cat(arg));
}

static void cmd_help(const char* arg);

static void cmd_clear(const char* arg) {
    (void)arg;
    clear(rgb(0, 0, 0));
    set_cursor(0, 0);
}

static void cmd_ls(const char* arg) {
    while (arg && *arg == ' ') arg++;
    resolve_error(fat32_list_files(arg));
}

static void cmd_echo(const char* arg) {
    print(arg);
}

bool parse_command(const char* input, parsed_command_t* out) {
    if (!input || !out) return false;

    out->command[0] = '\0';
    out->arg[0] = '\0';

    uint32_t i = 0;
    while (input[i] == ' ') i++;

    uint32_t c = 0;
    while (input[i] && input[i] != ' ' && c < LINE_CAPACITY - 1) {
        out->command[c++] = input[i++];
    }
    out->command[c] = '\0';

    if (c == 0) {
        return false;
    }

    while (input[i] == ' ') i++;

    uint32_t a = 0;
    while (input[i] && a < LINE_CAPACITY - 1) {
        out->arg[a++] = input[i++];
    }
    out->arg[a] = '\0';

    return true;
}

static void cmd_run(const char* arg) {
    parsed_command_t sub;
    if (!parse_command(arg, &sub)) {
        print("Usage: run <program> [args]");
        return;
    }

    args_set(sub.arg);
    exec_program(sub.command);
    args_set("");
    display_close();
}

static void cmd_time(const char* arg) {
    (void)arg;
    print_format_time();
}

static void cmd_logo(const char* arg) {
    (void)arg;
    draw_os_logo();
}

static const command_t commands[] = {
    { "help", cmd_help },
    { "clear", cmd_clear },
    { "ls", cmd_ls },
    { "echo", cmd_echo },
    { "run", cmd_run },
    { "time", cmd_time },
    { "logo", cmd_logo },
    { "mkdir", cmd_mkdir },
    { "rmdir", cmd_rmdir },
    { "cat", cmd_cat },
    { "rm", cmd_rm },
    { "mv", cmd_mv },
    { "cp", cmd_cp },
    { "cd", cmd_cd },
    { "pwd", cmd_pwd },
    { "shutdown", cmd_shutdown },
    { "reboot", cmd_reboot },
    { "sleep", cmd_sleep },
    { "zash", cmd_zash },
    { "filesize", cmd_filesize },
    { "uptime", cmd_uptime }
};

static void cmd_help(const char* arg) {
    (void)arg;
    print("Commands: ");
    for (uint32_t i = 0; i < COMMAND_COUNT; i++) {
        print(commands[i].name);
        if (i + 1 < COMMAND_COUNT) print(", ");
    }
}

void execute(const char* command, const char* arg) {
    for (uint32_t i = 0; i < COMMAND_COUNT; i++) {
        if (strcmp(command, commands[i].name) == 0) {
            commands[i].run(arg);
            return;
        }
    }

    char bin_path[128];
    strcpy(bin_path, "/bin/");
    strcat(bin_path, command);
    strcat(bin_path, ".zrn");

    file_info_t info;
    if (fs_find_file(bin_path, &info) == FS_OK) {
        char run_arg[256];
        strcpy(run_arg, bin_path);
        if (arg && arg[0] != '\0') {
            strcat(run_arg, " ");
            strcat(run_arg, arg);
        }
        cmd_run(run_arg);
        return;
    }

    print("Usage: No command found");
}

static void cursor_to(line_t* line, uint32_t p) {
    set_cursor(line->start_x + p, line->start_y);
    update_cursor();
    if (p < line->length) {
        draw_char(get_raw_cursor_x(), get_raw_cursor_y(), line->buf[p], BACKGROUND_COLOR);
    }
}

static void erase_cell(line_t* line, uint32_t col) {
    set_cursor(col, line->start_y);
    draw_black_square(get_raw_cursor_x(), get_raw_cursor_y(), BACKGROUND_COLOR);
}

static void redraw_tail(line_t* line, uint32_t from, uint32_t old_len) {
    for (uint32_t i = from; i < line->length; i++) {
        erase_cell(line, line->start_x + i);
        set_cursor(line->start_x + i, line->start_y);
        print_char(line->buf[i], TEXT_COLOR);
    }
    for (uint32_t i = line->length; i < old_len; i++) {
        erase_cell(line, line->start_x + i);
    }
    cursor_to(line, line->pos);
}

static void draw_cell(line_t* line, uint32_t i) {
    erase_cursor();
    set_cursor(line->start_x + i, line->start_y);
    draw_black_square(get_raw_cursor_x(), get_raw_cursor_y(), BACKGROUND_COLOR);
    if (i < line->length) {
        draw_char(get_raw_cursor_x(), get_raw_cursor_y(), line->buf[i], TEXT_COLOR);
    }
}

static void move_to(line_t* line, uint32_t new_pos) {
    draw_cell(line, line->pos);
    line->pos = new_pos;
    cursor_to(line, line->pos);
}

static void line_begin(line_t* line) {
    line->start_x = get_cursor_x();
    line->start_y = get_cursor_y();
}

static void line_reset(line_t* line) {
    line->length = 0;
    line->pos = 0;
    line->buf[0] = '\0';
    line->hist_nav = line->hist_count;
}

static void history_add(line_t* line) {
    if (line->length == 0) return;

    if (line->hist_count > 0) {
        const uint8_t* last = line->history[line->hist_count - 1];
        uint32_t i = 0;
        while (last[i] && last[i] == line->buf[i]) i++;
        if (last[i] == '\0' && line->buf[i] == '\0') return;
    }

    if (line->hist_count == HISTORY_SIZE) {
        for (uint32_t i = 1; i < HISTORY_SIZE; i++) {
            for (uint32_t j = 0; j < LINE_CAPACITY; j++) {
                line->history[i - 1][j] = line->history[i][j];
            }
        }
        line->hist_count--;
    }

    uint32_t j = 0;
    while (line->buf[j]) {
        line->history[line->hist_count][j] = line->buf[j];
        j++;
    }
    line->history[line->hist_count][j] = '\0';
    line->hist_count++;
}

static void line_load(line_t* line, const uint8_t* text) {
    uint32_t old_len = line->length;
    uint32_t i = 0;
    while (text[i] && i < LINE_CAPACITY - 1) {
        line->buf[i] = text[i];
        i++;
    }
    line->buf[i] = '\0';
    line->length = i;
    line->pos = i;
    redraw_tail(line, 0, old_len);
}

static void line_up(line_t* line) {
    if (line->hist_nav == 0) return;

    if (line->hist_nav == line->hist_count) {
        for (uint32_t i = 0; i <= line->length; i++) line->draft[i] = line->buf[i];
    }
    line->hist_nav--;
    line_load(line, line->history[line->hist_nav]);
}

static void line_down(line_t* line) {
    if (line->hist_nav >= line->hist_count) return;

    line->hist_nav++;
    if (line->hist_nav == line->hist_count) {
        line_load(line, line->draft);
    } else {
        line_load(line, line->history[line->hist_nav]);
    }
}

static void line_left(line_t* line) {
    if (line->pos == 0) return;
    move_to(line, line->pos - 1);
}

static void line_right(line_t* line) {
    if (line->pos >= line->length) return;
    move_to(line, line->pos + 1);
}

static void line_home(line_t* line) {
    move_to(line, 0);
}

static void line_end(line_t* line) {
    move_to(line, line->length);
}

static void line_insert(line_t* line, char ch) {
    if (line->length >= LINE_CAPACITY - 1) return;

    for (uint32_t i = line->length; i > line->pos; i--) {
        line->buf[i] = line->buf[i - 1];
    }
    line->buf[line->pos] = (uint8_t)ch;
    line->length++;
    line->buf[line->length] = '\0';
    line->pos++;

    redraw_tail(line, line->pos - 1, line->length - 1);
}

static void line_backspace(line_t* line) {
    if (line->pos == 0) return;

    for (uint32_t i = line->pos; i < line->length; i++) {
        line->buf[i - 1] = line->buf[i];
    }
    line->length--;
    line->pos--;
    line->buf[line->length] = '\0';

    redraw_tail(line, line->pos, line->length + 1);
}

static void line_tab(line_t* line) {
    for (int i = 0; i < 4; i++) line_insert(line, ' ');
}

static void line_submit(line_t* line) {
    line->buf[line->length] = '\0';
    line_end(line);
    new_line();

    parsed_command_t cmd;
    if (parse_command((const char*)line->buf, &cmd)) {
        history_add(line);
        execute(cmd.command, cmd.arg);
    }

    line_reset(line);
    print(PROMPT);
    line_begin(line);
}

static void handle_key(line_t* line, uint8_t ch) {
    if (ch == '\n')            line_submit(line);
    else if (ch == '\b')       line_backspace(line);
    else if (ch == '\t')       line_tab(line);
    else if (ch == KEY_LEFT)   line_left(line);
    else if (ch == KEY_RIGHT)  line_right(line);
    else if (ch == KEY_UP)     line_up(line);
    else if (ch == KEY_DOWN)   line_down(line);
    else if (ch == KEY_HOME)   line_home(line);
    else if (ch == KEY_END)    line_end(line);
    else                       line_insert(line, (char)ch);
}

void shell_main(void) {
    system_init();
    draw_os_logo();

    static line_t line;
    line.hist_count = 0;
    line.hist_nav = 0;
    line_reset(&line);
    startup_init();

    print(PROMPT);
    line_begin(&line);

    while (1) {
        if (!console_suspended && keyboard_has_input()) {
            handle_key(&line, keyboard_read_char());
        }
        hlt();
    }
}

