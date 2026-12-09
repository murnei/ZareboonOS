ENTRY(_start)

SECTIONS {
    . = 0x10000;
    .text : {
        *(.text.entry)
        *(.text*)
    }
    .syscalls : {
        *(.syscalls)
    }

    .rodata : { *(.rodata*) }
    .data   : { *(.data*)   }

    .bss : {
        *(.bss*)
        *(COMMON)
        . = ALIGN(16);
        kernel_stack_bottom = .;
        . += 16384;
        kernel_stack_top = .;
    }

    /DISCARD/ : { *(.note*) *(.comment) *(.eh_frame*) }
}
