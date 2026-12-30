#!/bin/bash
# 编译并启动引导扇区。退出 QEMU：Ctrl-A 再按 X
set -e
cd "$(dirname "$0")"
gcc -m32 -c -o /tmp/mbr.o mbr.S
ld -m elf_i386 -Ttext 0x7c00 --oformat binary -o /tmp/mbr.bin /tmp/mbr.o    # BIOS 固定把它放到 0x7c00
ls -l /tmp/mbr.bin
qemu-system-x86_64 -nographic -net none -drive file=/tmp/mbr.bin,format=raw
