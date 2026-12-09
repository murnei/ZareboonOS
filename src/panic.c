#include "video/console.h"
#include "video/cursor.h"
#include "lib/stdio.h"
#include "lib/string.h"
#include "io.h"

#define CENTER_Y CONSOLE_ROWS / 2

uintptr_t __stack_chk_guard = 0x000aff0d;

static const char* exception_messages[] = {
    "DIVISION BY ZERO(#DE)",
    "DEBUG(#DB)",
    "NON-MASKABLE INTERRUPT(NMI)",
    "BREAKPOINT(#BP)",
    "OVERFLOW(#OF)",
    "BOUND RANGE EXCEEDED(#BR)",
    "INVALID OPCODE(#UD)",
    "DEVICE NOT AVAILABLE(#NM)",
    "DOUBLE FAULT(#DF)",
    "COPROCESSOR SEGMENT OVERRUN",
    "INVALID TSS(#TS)",
    "SEGMENT NOT PRESENT(#NP)",
    "STACK-SEGMENT FAULT(#SS)",
    "GENERAL PROTECTION FAULT(#GP)",
    "PAGE FAULT(#PF)",
    "RESERVED (15)",
    "X87 FLOATING-POINT EXCEPTION(#MF)",
    "ALIGNMENT CHECK(#AC)",
    "MACHINE CHECK(#MC)",
    "SIMD FLOATING-POINT EXCEPTION(#XM)",
    "VIRTUALIZATION EXCEPTION(#VE)",
    "CONTROL PROTECTION EXCEPTION(#CP)",
    "RESERVED (22)",
    "RESERVED (23)",
    "RESERVED (24)",
    "RESERVED (25)",
    "RESERVED (26)",
    "RESERVED (27)",
    "HYPERVISOR INJECTION EXCEPTION(#HV)",
    "VMM COMMUNICATION EXCEPTION(#VC)",
    "SECURITY EXCEPTION(#SX)",
    "RESERVED (31)"
};

static void print_centered(const char* str, int row) {
    int cols = CONSOLE_COLS / get_font_scale();
    int x = (cols - (int)strlen(str)) / 2;
    if (x < 0) x = 0;
    set_cursor(x, row);
    print("%s", str);
}

void kernel_panic(int exception) {
    cli();
    set_font_scale(1);
    hide_cursor();
    clear(rgb(18, 22, 33));

    int margin = 6;
    int row = 4;

    set_cursor(margin, row++);
    print("%C[ KERNEL PANIC ]%C  System halted due to a fatal exception.\n",
          rgb(255, 85, 85), rgb(255, 255, 255));

    row++;
    set_cursor(margin, row++);
    if (exception >= 0 && exception < 32) {
        print("%CException:%C  %s (Vector 0x%02X / %d)\n",
              rgb(130, 170, 255), rgb(255, 255, 255),
              exception_messages[exception], exception, exception);
    } else if (exception & 0xDEAD) {
        print("%CExceptio: %CArray bounds violation", rgb(255, 0, 0), rgb(255, 255, 255));
    } else {
        print("%CException:%C  UNEXPECTED ERROR (0x%X)\n",
              rgb(130, 170, 255), rgb(255, 255, 255), exception);
    }

    uint32_t cr0, cr2, cr3;
    asm("mov %%cr0, %0" : "=r"(cr0));
    asm("mov %%cr2, %0" : "=r"(cr2));
    asm("mov %%cr3, %0" : "=r"(cr3));

    row += 2;
    set_cursor(margin, row++);
    print("%CControl Registers:%C\n", rgb(130, 170, 255), rgb(255, 255, 255));
    set_cursor(margin, row++);
    print("CR0: 0x%08X   CR2 (Page Fault Addr): 0x%08X   CR3: 0x%08X\n", cr0, cr2, cr3);

    row += 3;
    set_cursor(margin, row++);
    print("%CPlease restart your computer manually.%C\n",
          rgb(160, 160, 160), rgb(255, 255, 255));

    for (;;)
        hlt();
}

void init_stack_protector(void) {
    uint32_t lo, hi;
    asm("rdtsc" : "=a"(lo), "=d"(hi));
    uintptr_t guard = lo ^ hi;
    if (guard != 0) {
        __stack_chk_guard = guard & 0xFFFFFF00;
    }
}

__attribute__((noreturn)) void __stack_chk_fail(void) {
      kernel_panic(0xDEAD);
      for (;;)
        asm("hlt");
}
