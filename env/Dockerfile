# 课程统一环境：编译器 + QEMU 虚拟机 + 制作启动盘的工具。
# 里面没有 Linux 内核源码。
FROM debian:trixie-slim

RUN apt-get update && apt-get install -y --no-install-recommends \
        gcc make libc6-dev binutils gdb strace file \
        qemu-system-x86 \
        bc bison flex libelf-dev libssl-dev cpio xz-utils kmod python3 perl rsync \
        busybox-static grub-common grub-pc-bin xorriso mtools e2fsprogs \
        curl ca-certificates git less nano \
    && rm -rf /var/lib/apt/lists/*

ENV LANG=C.UTF-8
WORKDIR /course
CMD ["bash"]
