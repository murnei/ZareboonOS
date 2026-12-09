# ZareboonOS

**ZareboonOS** is a standalone 32-bit x86 hobby operating system written from scratch in **C** and **NASM Assembly**, without external kernels or standard libraries.

## Features

- **Boot & Graphics**: Two-stage bootloader entering 32-bit protected mode and configuring a **1024×768** VBE linear framebuffer with a double-buffered display API.
- **Storage & FAT32**: Auto-detected **NVMe** and **ATA** disk drivers with a custom read/write **FAT32** filesystem supporting nested directories and path resolution.
- **Interactive Shell**: Built-in console shell with line editing, command history, file/directory utilities (`ls`, `cd`, `cat`, `cp`, `mv`, `rm`, `mkdir`, `rmdir`), and `zash` batch scripts (runs `/home/zrk.zh` at startup).
- **`.ZRN` Runtime & Syscalls**: Flat `.ZRN` binary loader (`0x00400000`) with a 30-entry syscall table covering graphics, `kmalloc`/`kfree` heap, filesystem I/O, PIT/RTC timing, and PS/2 keyboard/mouse events.
- **Interrupts & Diagnostics**: Remapped PIC, IDT handlers, and a kernel panic screen displaying CPU exceptions and control registers.

## Current status

Early experimental stage (**v0.4 Hamster**), actively developed and tested in QEMU. The OS runs in single-tasking protected mode without virtual memory/paging or multitasking, focused on low-level OS development and custom userspace tooling.

## Building

Requires `nasm`, `gcc` (multilib) + `ld` (or `clang` + `lld`), `dosfstools`, `mtools`, and `qemu-system-x86_64`:

```bash
cd build
./disk.sh       # choose 1 to generate fat_area.img from fs_prototype/
./lin_build.sh  # build and launch in QEMU (or ./build.sh for Clang + VNC)
```

Pass `nvme` (e.g., `./lin_build.sh nvme`) to boot with an emulated NVMe drive instead of IDE/ATA.

## Project structure

- `asm/` — MBR bootloader, stage-2 VBE/GDT loader, and ISR stubs
- `inc/`, `src/` — freestanding kernel (`drivers/`, `fs/`, `interrupts/`, `lib/`, `shell/`, `video/`)
- `build/` — linker script, build/disk scripts, and `fs_prototype/` (FAT32 image root)
