#!/bin/bash
# 第 17 课：取得内核源码，配置，编译，得到 bzImage。
set -e
. "$(dirname "$0")/versions.sh"

# 1. 源码只放进 Docker 卷（$SRC），不进课程文件夹。只取这一个版本，不要历史记录。
if [ ! -f "$SRC/Makefile" ]; then
    echo "== 下载 Linux $KERNEL_VERSION 源码到 $SRC（约 300 MB，只需要一次）"
    git clone -q --depth 1 -b "v$KERNEL_VERSION" -c advice.detachedHead=false "$KERNEL_GIT" "$SRC"
fi
cd "$SRC"
got=$(git rev-parse HEAD)
[ "$got" = "$KERNEL_COMMIT" ] || { echo "版本不对：$got"; exit 1; }

# 2. 配置：最小配置 + 我们自己挑的功能
echo "== 配置"
mkdir -p "$OUT"
make -s O="$OUT" tinyconfig
scripts/kconfig/merge_config.sh -m -O "$OUT" "$OUT/.config" "$HERE/kernel.config" >/dev/null
make -s O="$OUT" olddefconfig

# 有的选项依赖别的选项，没满足时会被悄悄去掉，所以要核对一遍
grep '^CONFIG' "$HERE/kernel.config" | while read -r line; do
    grep -qxF "$line" "$OUT/.config" || echo "注意：没有生效 $line"
done

# 3. 编译
echo "== 编译（$(nproc) 个核心）"
make -s O="$OUT" -j"$(nproc)" bzImage modules
ls -lh "$OUT/arch/x86/boot/bzImage"
