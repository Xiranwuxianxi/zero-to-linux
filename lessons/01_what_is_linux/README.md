# 第 1 课：Linux 是什么，先看全图

这一课不写代码。目标有三个：看懂整张地图，装好环境，亲眼看到自己的内核启动。

<p align="center">
<img src="../images/01-linus-torvalds.jpg" width="300" alt="Linus Torvalds 在 2014 年的 LinuxCon 上"><br>
<sub>Linux 的作者 Linus Torvalds，摄于 2014 年。1991 年他还是赫尔辛基大学的学生，出于兴趣开始写这个内核。<br>照片：Krd，<a href="https://creativecommons.org/licenses/by-sa/4.0">CC BY-SA 4.0</a>，<a href="https://commons.wikimedia.org/wiki/File:LinuxCon_Europe_Linus_Torvalds_03.jpg">来源</a></sub>
</p>


## 1. 先看图

```mermaid
flowchart TB
    subgraph U[用户态：普通程序]
        SH[shell] --- APP[浏览器、数据库、你写的程序] --- LIB[C 标准库]
    end
    U == 系统调用（第 13 课） ==> K
    subgraph K[内核态：Linux 内核]
        P[进程与调度<br/>第 11、15 课]
        M[内存管理<br/>第 9、10 课]
        F[文件系统 VFS<br/>第 14 课]
        N[网络<br/>第 21 课]
        S[锁与等待<br/>第 12 课]
        D[设备驱动<br/>第 16 课]
        I[启动、打印、中断<br/>第 6、7、8 课]
    end
    K == 读写寄存器、处理中断 ==> H[硬件：CPU、内存、硬盘、网卡、键盘]
```

- **内核**（kernel）是开机后一直运行的一个大程序。它直接控制硬件，并给别的程序提供服务。
- **用户态**是普通程序待的地方。它们碰不到硬件，要做什么都得请内核代劳，这个"请"的动作叫**系统调用**。

严格地说，Linux 只是内核的名字。Ubuntu、Debian 这些叫**发行版**，是"Linux 内核 + 一大堆用户态程序"的组合。本课程两样都会自己做。

## 2. 具体例子：在终端里敲 `cat hello.txt`

| 步骤 | 发生了什么 | 哪个框架负责 |
|---|---|---|
| 1 | 你按下键盘，硬件打断 CPU | 中断 |
| 2 | 内核把字符交给正在等输入的 shell | 驱动、等待队列 |
| 3 | shell 复制出一个新进程，让它变成 `cat` | 进程 |
| 4 | `cat` 需要内存放代码和数据 | 内存管理 |
| 5 | `cat` 请求打开并读取 `hello.txt` | 系统调用、文件系统 |
| 6 | 内容写到屏幕 | 驱动 |
| 7 | `cat` 结束，轮到 shell 继续运行 | 调度 |

一条最普通的命令，把主要框架走了一遍。学完第 16 课，这七步的每一步你都亲手写过。

## 3. 为什么需要内核

没有内核的年代，一台机器一次只能跑一个程序，每个程序都得自己会操作硬盘和屏幕。这带来三个麻烦：

1. **重复**：每个程序都要写一遍怎么控制硬件。于是有了**驱动**和**文件系统**，把硬件差异藏起来。
2. **冲突**：两个程序都想用 CPU 和内存。于是有了**调度**和**内存管理**，由一个中间人来分配。
3. **不安全**：一个程序写错，整台机器就死机。于是有了**用户态和内核态**，把程序关进各自的房间。

以后每一课都会先问"没有它会怎样"。记住麻烦是什么，框架为什么长这样就不难懂了。

<p align="center">
<img src="../images/01-frontier.jpg" width="560" alt="Frontier 超级计算机的机柜"><br>
<sub>美国橡树岭国家实验室的超级计算机 Frontier，运行的是 Linux。从 2017 年底起，全球最快的 500 台超级计算机全部使用 Linux。<br>照片：OLCF at ORNL，<a href="https://creativecommons.org/licenses/by/2.0">CC BY 2.0</a>，<a href="https://commons.wikimedia.org/wiki/File:Frontier_Supercomputer_(2).jpg">来源</a></sub>
</p>


## 4. 本课程用的版本

| 项目 | 选择 | 理由 |
|---|---|---|
| Linux 内核 | **7.3.11**（2026-12-23 发布） | 7.3 是当前最新的长期支持系列，[官方](https://www.kernel.org/category/releases.html)预计维护到 2028 年 10 月 |
| 固定到 | 提交 `5e357b17c0c2` | 内核天天在改，不固定的话行号很快就对不上 |
| CPU 架构 | x86-64 | 你的电脑大概率就是它 |

课程文件夹里**没有**内核源码。讲到哪段代码，就给一个云端链接，例如 [`init/main.c:1000`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/init/main.c#L1000)，点开直接跳到那一行。

源码目录很大，但只要认识这几个：

| 目录 | 内容 |
|---|---|
| [arch/](https://github.com/gregkh/linux/tree/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/arch) | 和具体 CPU 有关的代码，我们只看 `arch/x86` |
| [init/](https://github.com/gregkh/linux/tree/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/init) | 启动流程 |
| [kernel/](https://github.com/gregkh/linux/tree/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/kernel) | 进程、调度、锁、时间、打印 |
| [mm/](https://github.com/gregkh/linux/tree/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/mm) | 内存管理 |
| [fs/](https://github.com/gregkh/linux/tree/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/fs) | 文件系统 |
| [net/](https://github.com/gregkh/linux/tree/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/net) | 网络 |
| [drivers/](https://github.com/gregkh/linux/tree/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/drivers) | 设备驱动，整个源码里最大的一块 |
| [include/](https://github.com/gregkh/linux/tree/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/include) | 头文件：各部分共用的声明 |

## 5. 学习方法：同一个框架看两遍

真正的 Linux 有几千万行，直接读会淹死。本课程每个框架都分两步：

1. **先写小的**：[minilinux/](../../minilinux/) 是一个约 3000 行的迷你内核，每课加一个框架，马上能运行。
2. **再看大的**：写过之后，再去看 Linux 里对应的几十行，你会发现骨架是一样的，多出来的主要是多核、性能和安全。

迷你内核的系统调用编号和 Linux 完全一致。到第 17 课，你会把自己写的 shell **原封不动**放到真正的 Linux 7.3.11 上运行。

## 6. 装环境

课程用 Docker 提供统一环境，里面有编译器和 QEMU。QEMU 是用软件模拟的一台电脑，内核写坏了，关掉重来就行，不会伤到你的机器。

1. 安装 [Docker Desktop](https://www.docker.com/products/docker-desktop/) 并启动它。
2. 在课程根目录打开终端，进入课程环境（第一次会下载并构建，要等几分钟）：

```powershell
.\course.cmd
```

看到 `root@...:/course#` 就进来了。以后所有命令，除非特别说明，都在这里面输入。输入 `exit` 离开。

> 已经在用 Linux 或 Mac 的，运行 `./course.sh`，效果一样。

现在启动你将要亲手写出来的内核：

```bash
cd minilinux
make run
```

出现 `/ $` 之后试试 `hello`、`ls /bin`、`cat /proc/tasks`、`echo hi | cat`。输入 `poweroff` 关机。
卡住时，按 `Ctrl-A`，松开，再按 `X`，强制退出 QEMU。

## 7. 课后练习

1. 用自己的话说明"内核"和"发行版"的区别。
2. 在上面的七步里，哪几步发生在内核态？
3. 打开 [`init/main.c:1000`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/init/main.c#L1000)，往下滚动，找出三个名字里能猜到用途的函数。

<details>
<summary>参考答案</summary>

1. 内核是直接管理硬件、提供系统调用的那个程序；发行版是内核加上 shell、常用命令、软件包管理器等用户态程序，组合成能直接使用的系统。
2. 第 1、2、4 步在内核态。第 3、5、6、7 步都由用户态程序发起，真正的工作在内核态完成。
3. 例如 `trap_init`（异常）、`mm_core_init`（内存）、`sched_init`（调度）、`init_IRQ`（中断）、`time_init`（时钟）、`console_init`（控制台）。

</details>

下一课：[第 2 课 命令行与 Shell](../02_shell/README.md)
