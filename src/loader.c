#include "drivers/keyboard.h"
#include "lib/stdint.h"
#include "lib/stdio.h"
#include "lib/string.h"
#include "fs/file.h"
#include "fs/fs.h"
#include "video/display.h"
#include "video/console.h"
#include "io.h"

#define SYSCALL_TABLE_PTR_ADDR 0x50000
#define PROGRAM_LOAD_ADDR 0x00400000
#define PROGRAM_MAX_SIZE  0x00800000

#define CUR_ZRN_VER 1

typedef struct {
    char magic[4];
    uint32_t header_size;
    uint32_t version;
    uint32_t flags;
    uint32_t code_size;
    uint32_t reserved[3];
} zrn_header_t;

extern void* get_syscall_table(void);

volatile bool app_running = false;
static void* app_jmp[5];

static void run_program(uint32_t entry_addr, void* syscall_table_ptr) {
    asm(
        "pushl %%ebp\n\t"
        "pushl %%ebx\n\t"
        "pushl %%esi\n\t"
        "pushl %%edi\n\t"
        "call *%%ecx\n\t"
        "cld\n\t"
        "popl %%edi\n\t"
        "popl %%esi\n\t"
        "popl %%ebx\n\t"
        "popl %%ebp\n\t"
        : "+a"(syscall_table_ptr), "+c"(entry_addr)
        :
        : "edx", "cc", "memory"
    );
}

static bool check_header(zrn_header_t* header, uint32_t file_size) {
    if (memcmp(header->magic, ".ZRN", 4) != 0) {
        print("Not zrn");
        return false;
    }

    if (header->version != CUR_ZRN_VER) {
        print("Unsupported ZRN version");
        return false;
    }

    if (header->header_size < sizeof(zrn_header_t) ||
        header->header_size > file_size) {
        print("Invalid header size");
        return false;
    }

    if (header->code_size != file_size - header->header_size) {
        print("Invalid code size");
        return false;
    }

    return true;
}

void app_abort(void) {
    if (!app_running) return;
    app_running = false;
    __builtin_longjmp(app_jmp, 1);
}

bool exec_program(const char* filename) {
    file_info_t info;

    if (fs_find_file(filename, &info) != FS_OK) {
        print("File not found");
        return false;
    }

    if (info.file_size < sizeof(zrn_header_t) || info.file_size > PROGRAM_MAX_SIZE) {
        print("Invalid file size");
        return false;
    }

    uint8_t* load_addr = (uint8_t*)PROGRAM_LOAD_ADDR;
    memset(load_addr, 0, PROGRAM_MAX_SIZE);

    uint32_t read = fs_read_file(&info, load_addr, info.file_size);
    if (read != info.file_size) {
        print("Failed to read full file");
        return false;
    }

    zrn_header_t* header = (zrn_header_t*)load_addr;
    if (!check_header(header, info.file_size)) {
        return false;
    }

    *(void**)SYSCALL_TABLE_PTR_ADDR = get_syscall_table();

    app_running = true;
    keyboard_clear_buffers();

    if (__builtin_setjmp(app_jmp) == 0) {
        run_program(PROGRAM_LOAD_ADDR + header->header_size, get_syscall_table());
        app_running = false;
        keyboard_clear_buffers();
        if (display_close()) {
            clear(rgb(0, 0, 0));
        }
        return true;
    }

    sti();
    keyboard_clear_buffers();
    if (display_close()) {
        clear(rgb(0, 0, 0));
    }
    print("^C");
    return false;
}
