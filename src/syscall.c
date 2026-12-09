#include "drivers/mouse.h"
#include "drivers/keyboard.h"
#include "lib/stdint.h"
#include "lib/stdlib.h"
#include "fs/file.h"
#include "fs/directory.h"
#include "video/display.h"
#include "video/console.h"
#include "shell/args.h"
#include "time.h"
#include "system.h"
#include "loader.h"

void print_char(uint8_t ch, uint32_t color);
void get_time(struct time_now* t);
void get_mouse_event(mouse_event_t* event);
int get_file_size(const char* filename, size_t* size);
char keyboard_read_char(void);
bool is_mouse_event(void);
const uint8_t* get_font(uint8_t c);

typedef enum {
    SYS_CLEAR = 0,
    SYS_SLEEP = 1,
    SYS_GET_TIME = 2,
    SYS_DISPLAY_OPEN = 3,
    SYS_DISPLAY_PIXEL = 4,
    SYS_DISPLAY_PRESENT = 5,
    SYS_GETCH = 6,
    SYS_GET_FONT = 7,
    SYS_DISPLAY_FILL = 8,
    SYS_DISPLAY_CLOSE = 9,
    SYS_MKDIR = 10,
    SYS_RMDIR = 11,
    SYS_PUTC = 12,
    SYS_CREATE_FILE = 13,
    SYS_WRITE_FILE = 14,
    SYS_READ_FILE = 15,
    SYS_ARGS = 16,
    SYS_EXIT = 17,
    SYS_IS_MOUSE_EVENT = 18,
    SYS_GET_MOUSE_EVENT = 19,
    SYS_GET_FILE_SIZE = 20,
    SYS_DISPLAY_GET_PIXEL = 21,
    SYS_KMALLOC = 22,
    SYS_KFREE = 23,
    SYS_REBOOT = 24,
    SYS_SHUTDOWN = 25,
    SYS_GET_BACKBUFFER = 26,
    SYS_MARK_DIRTY = 27,
    SYS_GET_TICKS = 28,
    SYS_GET_KEY_EVENT = 29,
    SYS_COUNT
} syscall_id_t;

static void* syscall_table[SYS_COUNT];

static int syscall_unsupported(void) {
    return -1;
}

void syscalls_init(void) {
    for (uint32_t i = 0; i < SYS_COUNT; i++) {
        syscall_table[i] = (void*)syscall_unsupported;
    }

    syscall_table[SYS_CLEAR] = (void*)clear;
    syscall_table[SYS_SLEEP] = (void*)sleep;
    syscall_table[SYS_GET_TIME] = (void*)get_time;
    syscall_table[SYS_GETCH] = (void*)keyboard_read_char;
    syscall_table[SYS_GET_FONT] = (void*)get_font;
    syscall_table[SYS_DISPLAY_OPEN] = (void*)display_open;
    syscall_table[SYS_DISPLAY_PIXEL] = (void*)display_pixel;
    syscall_table[SYS_DISPLAY_PRESENT] = (void*)display_present;
    syscall_table[SYS_DISPLAY_FILL] = (void*)display_fill;
    syscall_table[SYS_DISPLAY_CLOSE] = (void*)display_close;
    syscall_table[SYS_MKDIR] = (void*)make_dir;
    syscall_table[SYS_RMDIR] = (void*)remove_dir;
    syscall_table[SYS_PUTC] = (void*)print_char;
    syscall_table[SYS_CREATE_FILE] = (void*)fs_create_file;
    syscall_table[SYS_WRITE_FILE] = (void*)fs_write_file;
    syscall_table[SYS_READ_FILE] = (void*)sys_read_file;
    syscall_table[SYS_ARGS] = (void*)args_get;
    syscall_table[SYS_EXIT] = (void*)app_abort;
    syscall_table[SYS_IS_MOUSE_EVENT] = (void*)is_mouse_event;
    syscall_table[SYS_GET_MOUSE_EVENT] = (void*)get_mouse_event;
    syscall_table[SYS_GET_FILE_SIZE] = (void*)get_file_size;
    syscall_table[SYS_DISPLAY_GET_PIXEL] = (void*)display_get_pixel;
    syscall_table[SYS_KMALLOC] = (void*)kmalloc;
    syscall_table[SYS_KFREE] = (void*)kfree;
    syscall_table[SYS_REBOOT] = (void*)system_reboot;
    syscall_table[SYS_SHUTDOWN] = (void*)system_shutdown;
    syscall_table[SYS_GET_BACKBUFFER] = (void*)get_backbuffer;
    syscall_table[SYS_MARK_DIRTY] = (void*)display_mark_dirty;
    syscall_table[SYS_GET_TICKS] = (void*)get_ticks;
    syscall_table[SYS_GET_KEY_EVENT] = (void*)keyboard_read_event;
}

void* get_syscall_table(void) {
    return (void*)syscall_table;
}

