#!/bin/bash
# 第 20 课：编译内核模块。完成后重新运行 3-make-rootfs.sh，模块就会进入系统。
set -e
. "$(dirname "$0")/versions.sh"
rm -rf "$BUILD/module" && cp -r "$HERE/module/hello" "$BUILD/module"
make -s -C "$BUILD/module" KDIR="$OUT"
ls -lh "$BUILD/module/hello.ko"
