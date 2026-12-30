#!/bin/bash
# 第 20 课：给 Linux 加一个新的系统调用 mysum(a, b)，编号 548。
# 只改 Docker 卷里的源码。运行 ./apply.sh undo 可以还原。
set -e
. "$(dirname "$0")/../versions.sh"
cd "$SRC"
TBL=arch/x86/entry/syscalls/syscall_64.tbl
git checkout -q -- $TBL kernel/sys.c
[ "$1" = undo ] && { rm -f "$BUILD/syscall-test"; echo "已还原"; exit; }

# 1. 登记编号
printf '548\t64\tmysum\t\t\tsys_mysum\n' >> $TBL

# 2. 写实现
cat >> kernel/sys.c <<'C'

SYSCALL_DEFINE2(mysum, long, a, long, b)
{
	pr_info("mysum: pid %d (%s) 计算 %ld + %ld\n",
		task_tgid_vnr(current), current->comm, a, b);
	return a + b;
}
C
git diff --stat

# 3. 测试程序：C 标准库不认识新调用，用 syscall() 按编号调用
gcc -static -O1 -o "$BUILD/syscall-test" "$HERE/syscall/test.c"
