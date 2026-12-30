#!/bin/bash
# 第 19 课：做一块能自己启动的硬盘：引导程序 + 分区表 + ext4 根文件系统。
# 全程不需要管理员权限。
set -e
. "$(dirname "$0")/versions.sh"
R=$BUILD/disk-root
IMG=$BUILD/mylinux.img
PART_START=2048                             # 分区从第 2048 个扇区（1MB）开始，前面留给 GRUB
PART_MB=${PART_MB:-128}

# 1. 根文件系统：在第 18 课的基础上放进内核和 GRUB 的菜单
rm -rf "$R" && cp -a "$BUILD/rootfs" "$R"
rm -f "$R/init"                             # 从硬盘启动时，内核找的是 /sbin/init
mkdir -p "$R/boot/grub"
cp "$OUT/arch/x86/boot/bzImage" "$R/boot/vmlinuz"
cp "$HERE/grub.cfg" "$R/boot/grub/grub.cfg"

# 2. 用这个文件夹直接生成 ext4 分区
rm -f "$BUILD/part.img"
mke2fs -q -t ext4 -L mylinux -E root_owner=0:0 -O ^metadata_csum_seed,^orphan_file -d "$R" "$BUILD/part.img" "${PART_MB}M"

# 3. 生成 GRUB 的第二段程序，把读 ext4 所需的模块都打包进去
grub-mkimage -O i386-pc -o "$BUILD/core.img" -p '(hd0,msdos1)/boot/grub' \
    biosdisk part_msdos ext2 normal linux serial terminal echo test

# 4. 拼出整块硬盘
python3 "$HERE/mkdisk.py" "$IMG" /usr/lib/grub/i386-pc/boot.img "$BUILD/core.img" "$BUILD/part.img" $PART_START
ls -lh "$IMG"
