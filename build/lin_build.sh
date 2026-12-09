#!/bin/bash
set -e

ASM="../asm"
SRC="../src"
INC="../inc"

FS_LBA=96
KERNEL_LBA=3

CFLAGS=(
    -m32
    -march=i686
    -O2
    -ffreestanding
    -fno-pie
    -fno-stack-protector
    -nostdlib
    -nostdinc
    -fomit-frame-pointer
    -mregparm=3
    -fno-asynchronous-unwind-tables
    -fno-unwind-tables
    "-I$INC"
)

mkdir -p source

rm -f *.bin *.o os_image.bin qemu_debug.log
rm -f source/*

echo "[1/7] Building bootloader..."

nasm "$ASM/bootloader.asm" \
    -f bin \
    -o source/bootloader.bin

echo "[2/7] Building entry..."

nasm "$ASM/entry.asm" \
    -f elf32 \
    -o source/entry.o

OBJS=("source/entry.o")

echo "[3/7] Compiling C sources..."

while IFS= read -r src; do
    obj="source/$(basename "${src%.c}.o")"

    gcc "${CFLAGS[@]}" \
        -c "$src" \
        -o "$obj"

    OBJS+=("$obj")
done < <(find "$SRC" -type f -name '*.c' | sort)

echo "[4/7] Linking kernel..."

ld -m elf_i386 \
    -T linker.ld \
    --oformat binary \
    --gc-sections \
    "${OBJS[@]}" \
    -o source/kernel.bin

KERNEL_SIZE=$(stat -c%s source/kernel.bin)
KERNEL_SECTORS=$(((KERNEL_SIZE + 511) / 512))
KERNEL_MAX=$((FS_LBA - KERNEL_LBA))

echo "kernel.bin size = $KERNEL_SIZE bytes"
echo "loading $KERNEL_SECTORS sectors (max $KERNEL_MAX)"

if [ "$KERNEL_SECTORS" -gt "$KERNEL_MAX" ]; then
    echo "ERROR: kernel overlaps FAT area"
    exit 1
fi

echo "[5/7] Building stage2..."

nasm "$ASM/kernel.asm" \
    -f bin \
    -D "SECTOR_COUNT=$KERNEL_SECTORS" \
    -D "KERNEL_LBA=$KERNEL_LBA" \
    -o source/stage2.bin

STAGE2_SIZE=$(stat -c%s source/stage2.bin)
STAGE2_MAX=$(((KERNEL_LBA - 1) * 512))

echo "stage2.bin size = $STAGE2_SIZE bytes (max $STAGE2_MAX)"

if [ "$STAGE2_SIZE" -gt "$STAGE2_MAX" ]; then
    echo "ERROR: stage2 overlaps kernel"
    exit 1
fi

echo "[6/7] Creating OS image..."

if [ ! -f fat_area.img ]; then
    echo "ERROR: fat_area.img not found!"
    echo "Run ./disk.sh and create the FAT32 disk first."
    exit 1
fi

FAT_SECTORS=$((($(stat -c%s fat_area.img) + 511) / 512))
IMAGE_SECTORS=$((FS_LBA + FAT_SECTORS))

echo "image size = $IMAGE_SECTORS sectors"

dd if=/dev/zero \
    of=os_image.bin \
    bs=512 \
    count=$IMAGE_SECTORS \
    status=none

dd if=source/bootloader.bin \
    of=os_image.bin \
    bs=512 \
    count=1 \
    conv=notrunc \
    status=none

dd if=source/stage2.bin \
    of=os_image.bin \
    bs=512 \
    seek=1 \
    conv=notrunc \
    status=none

dd if=source/kernel.bin \
    of=os_image.bin \
    bs=512 \
    seek=$KERNEL_LBA \
    conv=notrunc \
    status=none

dd if=fat_area.img \
    of=os_image.bin \
    bs=512 \
    seek=$FS_LBA \
    conv=notrunc \
    status=none

sync_fat_back() {
    if [ -f os_image.bin ]; then
        dd if=os_image.bin of=fat_area.img bs=512 skip=$FS_LBA count=$FAT_SECTORS conv=notrunc status=none
        echo "FAT area saved back to fat_area.img"
    fi
}
trap sync_fat_back EXIT

DISK_DEV=(-device ide-hd,drive=disk,bootindex=0)
if [ "$1" = "nvme" ] || [ "$DISK" = "nvme" ]; then
    DISK_DEV=(-device nvme,serial=zareboon-nvme,drive=disk,bootindex=0)
    echo "Using NVMe drive..."
fi

qemu-system-x86_64 \
    -m 1G \
    -drive file=os_image.bin,format=raw,if=none,id=disk \
    "${DISK_DEV[@]}" \
    -monitor stdio \
    -d int,cpu_reset \
    -D qemu_debug.log \
    -audiodev pipewire,id=speaker \
    -machine pcspk-audiodev=speaker \
    ${QEMU_EXTRA_ARGS} \
    "$@"
