# 第 15 课：进程的一生——fork、exec、wait 和管道

前面的框架在这一课汇合。新增 [fork.c](../../minilinux/kernel/fork.c)、[exec.c](../../minilinux/kernel/exec.c)、[pipe.c](../../minilinux/kernel/pipe.c)，以及第一批真正的用户程序 [user/](../../minilinux/user/)。

## 1. 先看图

```mermaid
flowchart LR
    S[shell] -- fork --> C[shell 的副本]
    C -- execve --> L[变成 ls]
    L -- exit --> Z[僵尸，留着退出码]
    S -- wait --> Z
    Z -- 收走 --> E[彻底消失]
```

## 2. 具体例子

```bash
cd /course/minilinux && make run LESSON=15
```

```text
子进程：shared=200
父进程：shared=100，子进程退出码 7
管道收到 10000 字节
堆：新内存全是 0
[4 forktest] 缺页，已结束：ip=0x4011af 地址=0x0
写空指针的子进程被结束，状态 11
连续 fork 200 次：成功
```

看前两行：子进程把变量改成 200，父进程那边还是 100，说明它们的内存互相独立。

## 3. 为什么要分成 fork 和 exec 两步

直接提供一个"启动某程序"的调用不是更简单吗？分开的好处在于**两步之间的空档**：子进程此时还在运行 shell 的代码，可以从容地改接输入输出、换目录，然后再变成目标程序。目标程序对此毫不知情。

shell 的 `ls > out.txt` 就是这么实现的（见 [sh.c](../../minilinux/user/sh.c) 的 `spawn`）：

```text
fork
  └ 子进程：打开 out.txt → dup2 让 1 号指向它 → execve("/bin/ls")
```

<p align="center">
<img src="../images/15-pdp7.jpg" width="480" alt="DEC PDP-7 小型机"><br>
<sub>DEC PDP-7。1969 年，Ken Thompson 在同型号的机器上写出了最早的 Unix，<code>fork</code> 从那时起就有了。<br>照片：Toresbe，<a href="https://creativecommons.org/licenses/sa/1.0/">CC SA 1.0</a>，<a href="https://commons.wikimedia.org/wiki/File:Pdp7-oslo-2005.jpeg">来源</a></sub>
</p>


## 4. fork：调用一次，返回两次

```c
    struct pt_regs *child = ...子进程内核栈的顶部...;
    *child = *regs;
    child->ax = 0;                          /* fork 在子进程里返回 0 */
```

父进程进入内核时，现场保存在 `pt_regs` 里。给子进程复制一份，它"恢复现场"时，就会出现在同一个地方，做着同样的事。唯一的区别是 `rax`：子进程得到 0，父进程得到子进程的编号。程序靠这个区分自己是谁。

其余的部分：

- **内存**：`mm_copy`，用第 10 课的写时复制，几乎不花时间。
- **打开的文件**：引用计数加 1，共用同一个 `struct file`。
- **第一次运行**：在栈上伪造返回地址 `trap_return`，一切换过去，就直接回到用户态。

## 5. execve：换掉灵魂，保留躯壳

编号、打开的文件、父进程都不变，内存全部换新。

第一步检查 ELF 头，第二步照着表把每一段搬进内存（第 5 课用 `readelf` 看过这张表）：

```c
    for (int i = 0; i < h->phnum; i++, ph++) {
        if (ph->type != PT_LOAD || !ph->memsz)
            continue;
        ...
        if (write_mm(mm, ph->vaddr, inode->data + ph->offset, ph->filesz))
            return -ENOMEM;
```

`memsz` 可能比 `filesz` 大，多出来的是 `.bss`，也就是初始为 0 的变量。第一次碰到时会缺页，拿到的正好是清零的页，什么都不用做。

第三步在栈上摆好参数，格式是和所有程序的约定：

```text
高地址   "PATH=/bin" "ls" "-l"   ← 字符串本身
         0                       ← 环境变量结束
         envp[0] 的地址
         0                       ← 参数结束
         argv[1]、argv[0] 的地址
rsp →    argc
```

最后修改 `pt_regs`：`ip` 指向程序入口，`sp` 指向新的栈顶。系统调用"返回"时，就落到了新程序的第一条指令上。所以 `execve` 成功后不会返回，原来的程序已经不存在了。

程序的第一条指令不是 `main`，而是 `_start`：它从栈上取出参数，再调用 `main`。见 [ulib.c](../../minilinux/user/ulib.c) 开头。

**顺序很重要**：所有可能失败的步骤都要在换掉旧地址空间**之前**做完。换掉之后再失败，就没有程序可以返回了。

## 6. wait：为什么要有僵尸

子进程的退出码得有人来取。取之前，结构体不能释放。如果父进程一直不来取，僵尸就会越积越多，直到用光编号。

父进程调用 `wait` 时，子进程可能还没结束，于是用上第 12 课的 `wait_event`：睡到有孩子变成僵尸为止。

## 7. 管道：一头写，一头读

一块固定大小的缓冲区，两个计数器：

```c
    char buf[PIPE_SIZE - 64];
    size_t head, tail;                      /* 写了多少、读了多少，一直增加 */
```

`head - tail` 就是里面有多少数据，下标用取余得到。它们只增不减，这样就能区分"空"和"满"。

- 空了，读的人睡觉；满了，写的人睡觉。对方每次操作完，互相叫醒。
- 写的一端**全部关闭**后，读返回 0，表示结束。

最后一条是初学者最常踩的坑：shell 自己忘了关掉管道的写端，读的一方就会永远等下去。

## 8. 程序写错了会怎样

`forktest` 故意往地址 0 写数据。整个过程：

```text
CPU 查页表：地址 0 不存在 → 14 号异常 → trap_handler
→ handle_mm_fault：没有任何 VMA 包含它 → 失败
→ 来自用户态 → 只结束这个进程，状态设为 11
```

11 就是 Linux 里 SIGSEGV 的编号。你平时看到的 `Segmentation fault`，就是这么来的。

## 9. 对照 Linux

| 迷你内核 | Linux 7.3.11 |
|---|---|
| `do_fork` | [`kernel_clone`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/kernel/fork.c#L2754) → [`copy_process`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/kernel/fork.c#L2015) |
| `mm_copy` | [`copy_page_range`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/mm/memory.c#L1604) |
| `load_elf` | [`load_elf_binary`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/fs/binfmt_elf.c#L829) |
| 摆放参数 | [`create_elf_tables`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/fs/binfmt_elf.c#L165) |
| 不能回头的那一步 | [`begin_new_exec`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/fs/exec.c#L1136) |
| `do_exit` | [`do_exit`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/kernel/exit.c#L906) |
| 收养孤儿 | [`find_child_reaper`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/kernel/exit.c#L608) |
| `pipe_read` | [`anon_pipe_read`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/fs/pipe.c#L344) |

`copy_process` 很长，但主体是一串名字极有规律的调用：`copy_files`、`copy_fs`、`copy_mm`……每一行复制一样东西。如果传入"共享内存"的标志，`copy_mm` 就不复制，父子共用，这样得到的就是**线程**。在 Linux 里，线程和进程是同一种东西，只是共享得多一些。

> 多出来的部分：线程、信号、动态链接（先加载 `ld.so`，由它去找共享库）、`#!` 脚本、随机地址布局、命名空间（容器的基础）。

## 10. 课后练习

```bash
./check.sh 15
```

这次用真正的 Linux 系统调用来写。第二题完成后，你就写出了 Python 里 `subprocess.check_output` 的核心。

1. 下面的程序会打印几行？
   ```c
   fork(); fork(); printf("hi\n");
   ```
2. `cd` 为什么必须由 shell 自己执行，不能做成一个 `/bin/cd` 程序？

<details>
<summary>参考答案</summary>

1. 4 行。第一次 fork 后有 2 个进程，第二次之后有 4 个。
2. 当前目录是每个进程自己的。子进程改了自己的目录，然后退出，shell 的目录不会变。

</details>

上一课：[第 14 课](../14_vfs/README.md) ｜ 下一课：[第 16 课 驱动](../16_drivers/README.md)
