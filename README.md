# 从零造一个 Linux

给没有基础的人。先手写一个约 3000 行的迷你内核，理解每个框架；再编译真正的 Linux 7.3.11，搭出自己的、能从硬盘启动的系统。

- **版本固定**：Linux **7.3.11**（7.3 长期支持系列），提交 [`5e357b17c0c2`](https://github.com/gregkh/linux/tree/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f)。
- **不存放内核源码**：讲到哪里，就用链接指到云端的那一行。只有第 17 课编译内核时才需要完整源码，它会下载到 Docker 卷，不进这个文件夹。
- **不要求基础**：命令行、C 语言、汇编都从头讲。

<p align="center">
<img src="lessons/images/18-shell.png" width="640" alt="在自己的系统里执行命令"><br>
<sub>学完之后：自己编译的内核，自己组装的系统（真实运行截图）</sub>
</p>

## 开始

安装并启动 [Docker Desktop](https://www.docker.com/products/docker-desktop/)，然后在这个文件夹里运行（Linux 和 Mac 用 `./course.sh`）：

```powershell
.\course.cmd
```

第一次会自动构建环境，要等几分钟。进去之后，先看看你最终会写出什么：

```bash
cd minilinux && make run        # 输入 poweroff 关机；卡住时按 Ctrl-A，松开，再按 X
```

然后打开[第 1 课](lessons/01_what_is_linux/README.md)。

## 课程

### 第一部分：打基础

| 课 | 解决什么问题 | 练习 |
|---|---|---|
| [1. Linux 是什么](lessons/01_what_is_linux/README.md) | 整张地图，环境搭建 | 启动参考内核 |
| [2. 命令行与 Shell](lessons/02_shell/README.md) | 怎么和 Linux 说话 | 写脚本 |
| [3. C 语言（上）](lessons/03_c_basics/README.md) | 变量、指针、结构体 | 5 个函数 |
| [4. C 语言（下）](lessons/04_c_for_kernel/README.md) | 宏、函数指针、内核链表 | 7 个函数 |
| [5. 机器、汇编与链接](lessons/05_machine/README.md) | CPU 怎么执行，程序文件长什么样 | 不用库，直接调用内核 |

### 第二部分：手写内核，一课一个框架

| 课 | 解决什么问题 | 新增的代码 |
|---|---|---|
| [6. 启动](lessons/06_boot/README.md) | 从通电到第一行 C | `boot.S` `main.c` |
| [7. 打印](lessons/07_printk/README.md) | 怎么知道内核在干什么 | `console.c` `printk.c` |
| [8. 中断与时钟](lessons/08_interrupts/README.md) | 怎么响应外界 | `trap_entry.S` `trap.c` |
| [9. 物理内存](lessons/09_memory/README.md) | 内存怎么分、怎么收 | `page_alloc.c` `slab.c` |
| [10. 虚拟内存](lessons/10_paging/README.md) | 程序之间怎么互不干扰 | `vm.c` |
| [11. 进程与调度](lessons/11_scheduler/README.md) | 一个 CPU 怎么同时做很多事 | `switch.S` `sched.c` |
| [12. 同步与等待](lessons/12_sync/README.md) | 一起用时怎么不出乱子 | `sync.c` |
| [13. 系统调用](lessons/13_syscall/README.md) | 程序怎么安全地请内核帮忙 | `syscall_entry.S` `syscall.c` |
| [14. 文件系统](lessons/14_vfs/README.md) | 为什么一切皆文件 | `vfs.c` `ramfs.c` |
| [15. 进程的一生](lessons/15_process/README.md) | 程序怎么启动、结束、协作 | `fork.c` `exec.c` `pipe.c` |
| [16. 驱动](lessons/16_drivers/README.md) | 硬件怎么变成文件 | `drivers.c` |

### 第三部分：搭建真正的 Linux

| 课 | 解决什么问题 | 成果 |
|---|---|---|
| [17. 编译 Linux 7.3.11](lessons/17_build_kernel/README.md) | 怎么配置和编译 | 真内核运行你写的 shell |
| [18. 用户空间](lessons/18_userspace/README.md) | 内核之外还需要什么 | 有几百个命令的系统 |
| [19. 可启动的硬盘](lessons/19_disk/README.md) | 怎么自己启动、保存数据 | 硬盘镜像 |
| [20. 改造内核](lessons/20_extend_kernel/README.md) | 怎么给 Linux 加功能 | 内核模块、新的系统调用 |
| [21. 网络](lessons/21_network/README.md) | 数据包怎么走 | 自己系统上的网页服务 |
| [22. 毕业项目](lessons/22_final/README.md) | 真正学会了吗 | 从空文件夹自己写一遍 |

## 每课怎么学

1. 看图和例子，先知道要解决什么麻烦。
2. 运行本课的代码，看到效果。
3. 对照讲义读代码，再点开 Linux 的链接对比。
4. 做练习，然后检查：

```bash
./check.sh 9            # 检查第 9 课的 practice.c
./check.sh 9 answer     # 检查参考答案，用来确认环境没问题
```

第 3 课到第 16 课（第 6 课除外）都有自动检查的练习。

从零开始、每天一两个小时的话，按每周两课安排，大约三个月。这是按内容量估计的，没有真实学员的数据，按自己的节奏来就好。第 3、4、10、15 课值得多花时间。

## 文件夹

```text
lessons/      每课的讲义、练习、参考答案
minilinux/    迷你内核的参考实现，make run LESSON=9 就是编译到第 9 课为止
distro/       用真正的 Linux 7.3.11 搭建系统的脚本和配置
env/          Docker 环境
check.sh      检查练习
```

迷你内核为了好懂做了很多简化：只支持一个 CPU，没有信号、线程、权限和网络。它用来学习，不能当真正的系统使用。

讲义里的照片来自维基共享资源，作者和许可证见[图片出处](lessons/images/README.md)。
