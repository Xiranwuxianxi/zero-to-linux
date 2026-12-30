#!/bin/bash
# 启动做好的系统。
#   ./run.sh rootfs   内核 + initramfs（第 18 课）
#   ./run.sh disk     从硬盘镜像启动（第 19 课）
# 后面加 test 就是自动检查。退出 QEMU：Ctrl-A 再按 X。
set -e
. "$(dirname "$0")/versions.sh"
NET="-netdev user,id=n0,hostfwd=tcp::8080-:80 -device virtio-net-pci,netdev=n0,romfile="
case "$1" in
rootfs) ARGS="-kernel $OUT/arch/x86/boot/bzImage -initrd $BUILD/rootfs.cpio.gz" ;;
disk)   ARGS="-drive file=$BUILD/mylinux.img,format=raw,if=virtio" ;;
*)      sed -n '2,6p' "$0"; exit 1 ;;
esac
CMD=(qemu-system-x86_64 -m 256 -nographic -no-reboot $NET $ARGS)
[ "$1" = rootfs ] && CMD+=(-append "console=ttyS0 quiet")
if [ "$2" = test ]; then exec python3 "$HERE/test.py" "$1" "${CMD[@]}"; fi
exec "${CMD[@]}"
