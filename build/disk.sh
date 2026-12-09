#!/bin/bash
set -e

PROTOTYPE="fs_prototype"
DISK_NAME="fat_area.img"
CHOICE=
SRC="zrn"
INC="zrn/inc"

create_disk() {
    rm -f "$DISK_NAME"

    dd if=/dev/zero of="$DISK_NAME" bs=1M count=64
    mkfs.vfat -F 32 -n "DUD_DATA" "$DISK_NAME"
    mcopy -i $DISK_NAME -s $PROTOTYPE/* ::/
}

copy_file() {
    read -p "enter file name: " CHOICE
    CLEAN_NAME=$(basename "$CHOICE")

    mcopy -o -D o -i "$DISK_NAME" "$CHOICE" "::$CLEAN_NAME"
}

delete_file() {
    mdir -i "$DISK_NAME" ::*
    echo ""
    read -p "enter file name: " CHOICE
    mdel -i "$DISK_NAME" "::$CHOICE"
}

while true; do
    clear
    echo "=============================="
    echo "    ####   ###  ###  #   #    "
    echo "    #   #   #   #    # #      "
    echo "    #   #   #   ###  # #      "
    echo "    #   #   #     #  #  #     "
    echo "    ####   ###  ###  #   #    "
    echo "=============================="

    echo "0 - exit"
    echo "1 - create/recreate disk in fat32"
    echo "2 - copy file on disk"
    echo "3 - delete files from disk"

    read -p "your choice: " CHOICE

    case $CHOICE in
    0)
        clear
        break
        ;;
    1)
        create_disk
        ;;
    2)
        copy_file
        ;;
    3)
        delete_file
        ;;
    *)
        echo "Usage: no choice found"
        sleep 1
        ;;
    esac

    clear
done
