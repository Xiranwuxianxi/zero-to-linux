# 第 22 课：毕业项目——从空文件夹写出你自己的系统

看懂和写得出来是两回事。最后一课没有新知识，只有一个任务：**关掉参考代码，自己写一遍**。

分成甲乙两部分。甲是写内核，乙是搭系统，可以先做乙。

## 甲：手写内核

在课程根目录建一个自己的文件夹，从最少的文件开始：

```bash
cd /course && mkdir -p mykernel/kernel mykernel/include
cp minilinux/Makefile minilinux/kernel.ld minilinux/qemu_test.py mykernel/
cp -r minilinux/user minilinux/rootfs mykernel/
```

`Makefile`、链接脚本、用户程序和测试直接用现成的，`kernel/` 和 `include/` 下的每个文件都自己写。文件名要和参考实现相同，因为 `Makefile` 按名字找。

每完成一个里程碑，就运行测试：

```bash
cd /course/mykernel && make test LESSON=6
```

| 里程碑 | 要写的文件 | 测试 | 完成后你能说 |
|---|---|---|---|
| 1. 启动 | `boot.S` `main.c` | `LESSON=6` | 我的代码直接跑在硬件上 |
| 2. 打印 | `console.c` `printk.c` `string.c` | `LESSON=7` | 我能看到内核里发生了什么 |
| 3. 中断 | `trap_entry.S` `trap.c` | `LESSON=8` | 我的内核有心跳了 |
| 4. 内存 | `page_alloc.c` `slab.c` | `LESSON=9` | 我会管理内存 |
| 5. 页表 | `vm.c` | `LESSON=10` | 每个程序有独立的世界 |
| 6. 调度 | `switch.S` `sched.c` | `LESSON=11` | 我的内核能同时做几件事 |
| 7. 同步 | `sync.c` | `LESSON=12` | 大家不会互相踩脚 |
| 8. 系统调用 | `syscall_entry.S` `syscall.c` | `LESSON=13` | 我能安全地运行别人的程序 |
| 9. 文件 | `vfs.c` `ramfs.c` | `LESSON=14` | 一切皆文件 |
| 10. 进程 | `fork.c` `exec.c` `pipe.c` | `LESSON=15` | 我能启动程序 |
| 11. 驱动 | `drivers.c` | `LESSON=16` | 我有一个能用的系统了 |

规则：

- 测试检查的是演示的输出，所以 `main.c` 里的 `demo` 可以照抄，其他的自己写。
- 卡住超过半小时，可以看参考实现的**那一个函数**。看完关掉，再自己写。
- 不必和参考实现写得一样，通过测试就行。

### 内核不动了，怎么查

**① 用 gdb 停下来看**。终端 1：

```bash
cd /course/mykernel && make LESSON=9
qemu-system-x86_64 -m 128 -nographic -no-reboot -kernel build/9/kernel.elf -s -S
```

`-S` 是一开始就停住，`-s` 是等 gdb 来连接。再开一个 Windows 终端，用 `docker ps` 找到容器名，然后 `docker exec -it 容器名 bash` 进去，这是终端 2：

```bash
cd /course/mykernel
gdb build/9/kernel.elf -ex 'target remote :1234' -ex 'hbreak kmain' -ex c
```

常用命令：`n` 下一行，`s` 进入函数，`p 变量` 打印，`bt` 看调用过程，`info registers` 看寄存器。

**② QEMU 悄悄退出**，说明发生了 triple fault。在命令后面加 `-d int -D /tmp/int.log`，日志里最后几条异常就是线索，`v=0e` 是缺页，`CR2` 是出错的地址。

**③ 二分法**。在可疑的地方加 `printk`，看哪一句没有出现。

### 选做：让它更像 Linux

难度从低到高：

1. `/proc/interrupts` 和 `/dev/random`（第 16 课的练习）
2. `Ctrl-C` 和最简单的信号
3. `unlink`、`rm` 命令，释放文件占用的内存
4. 用 `struct` 加红黑树，代替调度器里从头找到尾的循环
5. 在 VGA 文字屏幕上输出（物理地址 `0xb8000`，每个字符两个字节）
6. virtio 硬盘驱动，加上你自己设计的文件系统
7. 第二个 CPU 核心。所有"关中断就安全"的地方都要重新想一遍

## 乙：搭建自己的 Linux

| 里程碑 | 完成的标志 |
|---|---|
| 1. 编译 7.3.11 内核 | `uname -r` 显示你起的名字（改 `CONFIG_LOCALVERSION`） |
| 2. 自己的根文件系统 | 有你自己的系统名字、欢迎词和启动脚本 |
| 3. 至少一个自己写的程序开机自动运行 | 例如第 21 课的网页服务器，写进 `inittab` |
| 4. 可启动的硬盘镜像 | 重启后数据还在 |
| 5. 一个自己写的内核模块 | 开机时由 `rcS` 自动加载 |
| 6. 一份说明文档 | 别人照着做，能得到同样的系统 |

全部完成后，这个系统里的每个文件从哪来、为什么在那里，你都能讲清楚。

用脚本自动检查现有的参考系统：

```bash
cd /course/distro
./run.sh rootfs test
./run.sh disk test
```

## 自测：能不能讲给别人听

合上所有资料，试着用五分钟讲清楚每一题：

1. 从按下电源到出现提示符，经过了哪几棒？
2. 敲下 `ls | wc -l`，内核里依次发生了什么？
3. 两个进程的 `0x400000` 为什么互不影响？
4. 一个死循环的程序为什么不会让电脑卡死？
5. 为什么读键盘的进程不占用 CPU？
6. 用户程序怎样进入内核？为什么不能跳到内核的任意位置？
7. `fork` 一个占用 4GB 内存的进程，为什么几乎瞬间完成？
8. 网线上来的一个包，怎样变成 `read()` 返回的数据？

讲不清楚的那题，就是该回去重看的那一课。

## 接下来往哪走

- **读内核**：从小文件开始。推荐 [fs/ramfs/](https://github.com/gregkh/linux/tree/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/fs/ramfs)、[drivers/char/mem.c](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/drivers/char/mem.c)、[samples/](https://github.com/gregkh/linux/tree/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/samples)。
- **官方文档**：[Documentation/](https://github.com/gregkh/linux/tree/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/Documentation)，网页版在 [docs.kernel.org](https://docs.kernel.org/)（它跟随最新版本，可能和 7.3.11 不同）。
- **提交补丁**：[`submitting-patches.rst`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/Documentation/process/submitting-patches.rst#L3)。第一个补丁可以从改正注释或文档里的错误开始。
- **从源码构建整套系统**：[Linux From Scratch](https://www.linuxfromscratch.org/)，连编译器都自己编译。

上一课：[第 21 课](../21_network/README.md) ｜ 回到[目录](../../README.md)
