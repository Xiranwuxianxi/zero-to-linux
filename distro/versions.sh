# 全课程统一的版本。改这里就会影响所有脚本，学习期间不要改。
KERNEL_VERSION=7.3.11
KERNEL_COMMIT=5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f
KERNEL_GIT=https://git.kernel.org/pub/scm/linux/kernel/git/stable/linux.git

# 编译用的目录。放在 Docker 卷里，不放进课程文件夹。
BUILD=${BUILD:-/build}
SRC=$BUILD/linux
OUT=$BUILD/out
HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)     # distro 文件夹
