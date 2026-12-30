#!/bin/bash
# 第 18 课：组装根文件系统。BusyBox 提供几百个常用命令，配置文件由我们自己写。
set -e
. "$(dirname "$0")/versions.sh"
R=$BUILD/rootfs
rm -rf "$R"
mkdir -p "$R"/{bin,sbin,usr/bin,usr/sbin,etc,dev,proc,sys,tmp,run,root,var/log,lib/modules}

# 1. BusyBox：一个文件，很多名字。用哪个名字启动，它就表现成哪个命令。
cp /usr/bin/busybox "$R/bin/busybox"
for name in $(busybox --list); do
    [ "$name" = busybox ] || ln -s busybox "$R/bin/$name"
done
ln -s ../bin/busybox "$R/sbin/init"
ln -s sbin/init "$R/init"                   # 作为 initramfs 使用时，内核找的是 /init

# 2. 我们自己写的配置和启动脚本
cp -r "$HERE/rootfs/." "$R/"
chmod +x "$R/etc/init.d/rcS" "$R/etc/udhcpc.sh"
chmod 1777 "$R/tmp"

# 3. 第二部分手写的程序也带上，放在 /usr/bin 里，名字前面加 my-
if [ -d "$BUILD/minilinux/build/16/user" ]; then
    for p in sh hello ls cat forktest; do
        cp "$BUILD/minilinux/build/16/user/$p" "$R/usr/bin/my-$p"
    done
fi

# 4. 第 20 课编译出来的内核模块（如果有）
[ -f "$BUILD/module/hello.ko" ] && cp "$BUILD/module/hello.ko" "$R/lib/modules/"
[ -f "$BUILD/syscall-test" ] && cp "$BUILD/syscall-test" "$R/usr/bin/"

# 5. 打包成 initramfs
(cd "$R" && find . | cpio -o -H newc -R 0:0 --quiet | gzip -1) > "$BUILD/rootfs.cpio.gz"
ls -lh "$BUILD/rootfs.cpio.gz"
