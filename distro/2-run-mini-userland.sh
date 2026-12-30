#!/bin/bash
# 第 17 课：用真正的 Linux 内核，运行我们在第二部分写的 init 和 shell。
set -e
. "$(dirname "$0")/versions.sh"
M=$BUILD/minilinux
rm -rf "$M" && cp -r "$HERE/../minilinux" "$M" && rm -rf "$M/build"
make -s -C "$M" LESSON=16
qemu() {
    "$@" -m 256 -nographic -no-reboot -kernel "$OUT/arch/x86/boot/bzImage" \
        -initrd "$M/build/16/initramfs.cpio" -append "console=ttyS0 quiet"
}
if [ "$1" = test ]; then qemu python3 "$HERE/test.py" mini qemu-system-x86_64
else qemu qemu-system-x86_64; fi
