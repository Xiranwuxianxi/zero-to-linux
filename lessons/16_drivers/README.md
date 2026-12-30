# 第 16 课：驱动——把硬件变成文件

最后一块拼图。新增 [drivers.c](../../minilinux/kernel/drivers.c)。完成后，你的内核就有了一个能打字的 shell。

## 1. 先看图

```mermaid
flowchart LR
    K[按下键盘] --> UART[串口芯片] -- 4 号中断 --> I[serial_irq<br/>取出字符]
    I --> L[行编辑<br/>回显、退格]
    L -- 按了回车，唤醒 --> W[正在 read 的 shell]
```

左半边由**中断**推动，右半边由**进程**推动，中间靠缓冲区和等待队列连接。几乎所有驱动都是这个形状。

## 2. 具体例子

```bash
cd /course/minilinux && make run
```

```text
init：pid=1，启动 shell
/ $ echo one two > /tmp/x
/ $ cat /tmp/x | cat
one two
/ $ cat /proc/tasks
  PID  PPID S  TICKS NAME
    0     0 R     45 idle
    1     0 S      1 init
    2     1 S      3 sh
```

尽情玩一会儿。从开机的第一条指令，到这个提示符，每一行代码你都能说出它在做什么。

## 3. 驱动是什么

驱动是一段代码，对下懂得某个硬件的脾气，对上提供统一的样子。在 Linux 里，"统一的样子"通常就是文件。

三大类：

| 类型 | 特点 | 例子 |
|---|---|---|
| 字符设备 | 像水流，一个接一个 | 键盘、串口、`/dev/null` |
| 块设备 | 能随机访问，按块读写 | 硬盘、U 盘 |
| 网络设备 | 收发数据包，不在 `/dev` 里 | 网卡 |

## 4. 最小的驱动：三行

```c
static ssize_t null_read(struct file *f, char *buf, size_t n)        { return 0; }
static ssize_t null_write(struct file *f, const char *buf, size_t n) { return n; }
```

`/dev/null` 是个黑洞：读它立刻结束，写进去的全部丢掉并假装成功。填进 `file_operations`，再登记一个名字，就是完整的驱动。

Linux 的 [`write_null`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/drivers/char/mem.c#L415) 也只有一句 `return count;`。

## 5. 终端：上半部和下半部

**中断这一侧**：字符来了，尽快取走。

```c
static void serial_irq(struct pt_regs *regs)
{
    while (inb(COM1 + 5) & 1)                           /* 还有没读的字符 */
        tty_input(inb(COM1));
}
```

`tty_input` 做行编辑：普通字符存起来并显示在屏幕上（**回显**）；退格则删掉一个；回车表示一整行好了，唤醒读的人。

你在终端里打字时，屏幕上的字不是键盘直接"打"上去的，而是内核回显的。输入密码时看不见字，就是关掉了回显。

**进程这一侧**：没有整行就睡。

```c
    wait_event(tty.wq, tty.head != tty.tail || tty.eof);
```

缓冲区有三个位置：`tail`（读到哪）、`head`（哪些可以读了）、`edit`（正在输入到哪）。`head` 到 `edit` 之间还没按回车，所以可以退格修改。

**中断处理函数里绝对不能睡觉**，它借用的是别人的时间。所以拿不到就丢，不能等。

<p align="center">
<img src="../images/16-teletype.jpg" width="480" alt="Altair 8800 计算机和 Teletype Model 33 电传打字机"><br>
<sub>右边是 Teletype Model 33 电传打字机：敲键盘发送字符，收到的字符打印在纸上。Linux 里终端叫 <code>tty</code>，就是 teletype 的缩写。左边是 1975 年的 Altair 8800 计算机。<br>照片：Tim Colegrove，<a href="https://creativecommons.org/licenses/by-sa/4.0">CC BY-SA 4.0</a>，<a href="https://commons.wikimedia.org/wiki/File:Altair_8800_and_Model_33_ASR_Teletype.jpg">来源</a></sub>
</p>


## 6. /proc：不存在的文件

`/proc/tasks` 不在任何地方，内容是**读的那一刻现场生成的**：

```c
    int (*show)(char *, size_t) = f->inode->private;
    ...
    size_t len = show(page, PAGE_SIZE);
```

这样就不用为"查看内存用量"单独发明系统调用，一个 `cat` 就够了。Linux 里 `ps`、`top`、`free` 的数据全部来自 `/proc`，不信可以运行 `strace ps`。

## 7. 对照 Linux

| 迷你内核 | Linux 7.3.11 |
|---|---|
| `register_chrdev` | [`__register_chrdev`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/fs/char_dev.c#L265) |
| `/dev/null`、`/dev/zero` | [`drivers/char/mem.c`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/drivers/char/mem.c#L647) |
| `serial_irq` | [`serial8250_rx_chars`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/drivers/tty/serial/8250/8250_port.c#L1678) |
| 行编辑 | [`n_tty_receive_char_canon`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/drivers/tty/n_tty.c#L1245) |
| 退格 | [`eraser`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/drivers/tty/n_tty.c#L925) |

**主设备号**：Linux 里字符设备有一对编号。`ls -l /dev/null` 会显示 `1, 3`：主编号 1 表示由哪个驱动负责，次编号 3 表示是这个驱动的第几个设备。打开设备文件时，内核按编号找到驱动，再换上它的操作表，见 [`chrdev_open`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/fs/char_dev.c#L370)。

> 多出来的部分：自动发现硬件（PCI、USB 会报告自己是谁，内核据此匹配驱动）；DMA（硬件直接读写内存，不用 CPU 一个字节一个字节搬）；电源管理；热插拔。

## 8. 第二部分小结

到这里，迷你内核有了：

```text
启动 → 打印 → 中断 → 物理内存 → 虚拟内存 → 调度 → 同步 → 系统调用 → 文件系统 → 进程 → 驱动
```

它**没有**的：多核、信号（所以 `Ctrl-C` 没反应）、线程、权限、网络、真正的硬盘。这些正是 Linux 那几千万行里的一部分。但骨架已经在你脑子里了。

## 9. 课后练习

```bash
./check.sh 16
```

改迷你内核：

1. 加一个 `/proc/interrupts`，显示每个硬件中断发生了多少次。
2. 加一个 `/dev/random`，每次读得到不同的字节。不要求安全，可以用 `rdtsc` 指令读 CPU 的计时器来当种子。
3. （挑战）支持 `Ctrl-C`：收到字符 3 时，结束前台进程。想清楚：谁是"前台"？能不能在中断里直接结束别的进程？

<details>
<summary>提示</summary>

1. 在 `trap_handler` 的硬件中断分支里，给一个数组加 1。
2. `static inline u64 rdtsc(void) { u32 a, d; asm volatile("rdtsc" : "=a"(a), "=d"(d)); return (u64)d << 32 | a; }`
3. 不能直接结束，它可能正拿着锁。常见做法是在它的 `task_struct` 里做个标记并叫醒它，等它**返回用户态之前**自己检查并退出。这正是 Linux 信号的工作方式。`wait_event` 也得能因为这个标记提前醒来。

</details>

上一课：[第 15 课](../15_process/README.md) ｜ 下一课：[第 17 课 编译真正的 Linux](../17_build_kernel/README.md)
