# 第 18 课：搭建用户空间——从内核到一个能用的系统

有了内核，还缺常用命令、启动脚本、配置文件。本课把它们组装成完整的系统。

## 1. 先看图

```mermaid
flowchart TB
    K[内核] --> I["/init → BusyBox init（1 号进程）"]
    I -- 读 /etc/inittab --> R["/etc/init.d/rcS<br/>挂载、主机名、网络"]
    I -- 一直守着 --> S["/bin/sh（登录 shell）"]
    R --> P["/proc、/sys、/dev"]
```

## 2. 动手

```bash
cd /course/distro
./3-make-rootfs.sh          # 组装根文件系统，打包
./run.sh rootfs             # 启动
```

```text
欢迎来到 My Linux 1.0
内核 7.3.11-mylinux，开机用时 2.28 秒

root@mylinux:~ #
```

这是一个完整的系统：`ls`、`vi`、`ps`、`top`、`ping`、`wget` 都能用。而它的压缩包只有 1.2 MB。

<p align="center">
<img src="../images/18-shell.png" width="640" alt="在自己的系统里执行命令"><br>
<sub>在我们自己组装的系统里执行命令（运行截图，启动参数同上一课的截图）。给了它 256 MB 内存，<code>free</code> 显示已用不到 5 MB。中间插进来的一行，是内核恰好在这时打印的消息。</sub>
</p>


## 3. BusyBox：一个文件，几百个命令

普通发行版里，`ls`、`cat`、`cp` 是几百个独立的文件。BusyBox 把它们合成了一个程序：

```bash
ls -l /bin/ls               # /bin/ls -> busybox，只是个链接
```

它启动时看自己是用什么名字被叫起来的（`argv[0]`），叫 `ls` 就表现成 `ls`。路由器、摄像头里的 Linux 大多用它。

我们用的是 Debian 编译好的静态版本，来自课程镜像。

<p align="center">
<img src="../images/18-router.jpg" width="420" alt="Linksys WRT54GL 路由器"><br>
<sub>Linksys WRT54GL 家用路由器，内部运行的就是 Linux。这类设备存储空间很小，正是 BusyBox 的用武之地。<br>照片：Vidarlo，<a href="https://creativecommons.org/licenses/by-sa/3.0/">CC BY-SA 3.0</a>，<a href="https://commons.wikimedia.org/wiki/File:Linksys_WRT54G.jpg">来源</a></sub>
</p>


## 4. 目录为什么这样分

| 目录 | 放什么 |
|---|---|
| `/bin`、`/sbin` | 基本命令、管理命令 |
| `/etc` | 配置文件，全是文本 |
| `/dev` | 设备文件，由内核自动生成 |
| `/proc`、`/sys` | 内核信息，不占硬盘 |
| `/tmp`、`/run` | 临时内容，重启就没了 |
| `/var` | 日志等会变化的数据 |
| `/root`、`/home` | 用户自己的文件 |

它们只是约定，内核唯一在意的是 init 在哪里。

## 5. 1 号进程和 inittab

内核只启动一个程序，其他一切都由它负责。它有三项职责：开机时把系统准备好；让重要的程序一直运行；收养并清理孤儿（第 15 课）。

[/etc/inittab](../../distro/rootfs/etc/inittab)：

```text
::sysinit:/etc/init.d/rcS
ttyS0::respawn:-/bin/sh
```

第一行：开机运行一次 `rcS`。第二行：在串口上启动 shell，退出了就重新启动（respawn）。你在第二部分写的 `init.c` 做的正是第二行的事。

Ubuntu 等发行版用 systemd 当 1 号进程，功能多得多，但职责相同。

## 6. 启动脚本

[/etc/init.d/rcS](../../distro/rootfs/etc/init.d/rcS) 就是普通的 shell 脚本。最重要的是这几句：

```sh
mount -t proc  proc /proc
mount -t sysfs sys  /sys
```

**挂载**就是把一个文件系统接到目录树的某个位置。`-t proc` 是类型，中间的 `proc` 是来源（这种虚拟文件系统随便写），`/proc` 是接在哪。

没有这一步，`/proc` 只是个空目录，`ps` 什么也看不到。

再往下是网络：打开网卡，用 `udhcpc` 向路由器要一个 IP 地址。细节留到第 21 课。

## 7. 改成你自己的系统

- 名字：改 [rootfs/etc/os-release](../../distro/rootfs/etc/os-release) 和 [rootfs/etc/hostname](../../distro/rootfs/etc/hostname)。
- 欢迎词、开机要做的事：改 `rcS`。
- 加自己的程序：**静态编译**后放进 `rootfs/bin/`。

```bash
mkdir -p rootfs/bin
gcc -static -o rootfs/bin/hi /tmp/hello.c
./3-make-rootfs.sh && ./run.sh rootfs
```

为什么要静态编译？普通编译的程序运行时还需要共享库（`libc.so`）和加载器（`ld.so`），我们的系统里没有。静态编译把需要的都装进程序自己。忘了加 `-static` 时，会看到让人困惑的 `not found`：文件明明在，找不到的其实是加载器。

> 在 Windows 上编辑脚本时，换行要用 LF 而不是 CRLF，否则会报 `not found`。VS Code 右下角可以切换。

## 8. 课后练习

1. 让系统开机时显示当前进程数。
2. 在运行中的系统里执行 `umount /proc`，再执行 `ps`，看看会怎样。怎么恢复？
3. 把 `inittab` 里的 `respawn` 改成 `once`，退出 shell 后会发生什么？

<details>
<summary>参考答案</summary>

1. 在 `rcS` 末尾加 `echo "进程数：$(ls -d /proc/[0-9]* | wc -l)"`。
2. `ps` 没有内容或报错。用 `mount -t proc proc /proc` 恢复。
3. shell 不再重启，串口上没有任何提示符，但系统还在运行。只能用 `Ctrl-A X` 退出 QEMU。

</details>

上一课：[第 17 课](../17_build_kernel/README.md) ｜ 下一课：[第 19 课 做成可启动的硬盘](../19_disk/README.md)
