#!/bin/bash
# 检查练习：./check.sh 9          检查第 9 课你写的 practice.c
#           ./check.sh 9 answer   检查参考答案，用来确认环境没问题
cd "$(dirname "$0")/lessons" || exit 1
n=$(printf '%02d' "$((10#${1:-0}))")
dir=$(echo "$n"_*)
[ -f "$dir/check.c" ] || { echo "第 ${1:-?} 课没有自动检查的练习"; exit 1; }
file=${2:-practice}
out=$(mktemp)
gcc -std=gnu11 -g -Wall -Wextra -Wno-unused-parameter -pthread -I. -DPRACTICE="\"$dir/$file.c\"" \
    -o "$out" "$dir/check.c" || { rm -f "$out"; echo "[编译失败] 先看上面第一条错误"; exit 1; }
"$out"; code=$?
rm -f "$out"
exit $code
