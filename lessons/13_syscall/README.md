# 第 13 课：用户态与系统调用——给程序画一条线

本课新增 [syscall_entry.S](../../minilinux/kernel/syscall_entry.S) 和 [syscall.c](../../minilinux/kernel/syscall.c)。从这里开始，内核有了"客人"。

## 1. 先看图

```mermaid
sequenceDiagram
    participant U as 用户程序（用户态）
    participant E as syscall_entry（汇编）
    participant K as do_syscall（C）
    U->>U: rax=1，rdi=1，rsi=地址，rdx=长度
    U->>E: syscall 指令，CPU 切到内核态
    E->>E: 换内核栈，保存全部寄存器
    E->>K: 查表：1 号是 sys_write
    K->>K: 检查参数，干活
    K->>E: 返回值写进 regs->ax
    E->>U: iretq，回到用户态，结果在 rax
```

## 2. 具体例子

```bash
cd /course/minilinux && make run LESSON=13
```

```text
准备进入用户态，pid=2
你好，我在用户态
[2 user] 一般保护错误，已结束：ip=0x40001f 地址=0x0
用户程序结束，内核还活着
```

这个用户程序做了三件事：请内核打印一行字，成功；问自己的编号，成功；然后擅自执行 `cli`（关中断），被 CPU 当场拦下，内核把它结束掉。

## 3. 为什么要分两种状态

CPU 提供了权限级别：0 级（**内核态**）什么都能做，3 级（**用户态**）受限制。

用户态**不能**：执行 `cli`、`hlt` 这类特权指令；改页表；访问页表里没有标"用户可访问"的内存。

于是程序再怎么写错，也只能伤到自己。代价是它连打印一行字都做不了，必须请内核帮忙，而且只能从内核**规定的入口**进去，不能跳到内核的任意位置。

## 4. 约定：编号加参数

```text
编号放 rax，参数依次放 rdi rsi rdx r10 r8，执行 syscall，结果在 rax
```

编号是和用户程序的永久约定。Linux 从不改动已有的编号，所以十几年前编译的程序今天还能跑。完整的表在 [`syscall_64.tbl`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/arch/x86/entry/syscalls/syscall_64.tbl#L12)：

```text
0	common	read			sys_read
1	common	write			sys_write
2	common	open			sys_open
```

我们的内核用了同样的编号。

<p align="center">
<img src="../images/13-opteron.jpg" width="440" alt="插在主板上的 AMD Opteron 处理器"><br>
<sub>AMD Opteron。2003 年推出的这个系列，是最早的 x86-64 处理器。本课程使用的 64 位指令集，包括 64 位模式下用 <code>syscall</code> 进入内核的约定，就是 AMD 设计的。<br>照片：David Bauer，<a href="https://creativecommons.org/licenses/by-sa/2.0">CC BY-SA 2.0</a>，<a href="https://commons.wikimedia.org/wiki/File:AMD_Opteron_848_in_Socket_940-flickr_-_by-sa_-_debauer1988.jpg">来源</a></sub>
</p>


## 5. 入口代码

`syscall` 指令做的事很少：返回地址存进 `rcx`，标志存进 `r11`，切到内核态，跳到事先登记的地址。**它不换栈**，所以第一件事是换：

```asm
syscall_entry:
    movq %rsp, user_rsp(%rip)       /* 先记住用户的栈 */
    movq kernel_rsp(%rip), %rsp     /* 换成当前进程的内核栈 */
```

为什么不能继续用用户的栈？用户可以把 `rsp` 设成任何值，比如内核某个变量的地址。内核一压栈，就把自己写坏了。

接着手工拼出一个 `struct pt_regs`，和中断的一模一样，这样返回时可以共用 `trap_return`。

返回之前，C 代码把结果写进 `regs->ax`，恢复寄存器时它自然就进了 `rax`。

## 6. 分发：函数指针数组

```c
static s64 (*const syscall_table[])(ARGS) = {
    [1]   = sys_write,
    [39]  = sys_getpid,
    [60]  = sys_exit,
    ...
};
```

`[39] = sys_getpid` 是"第 39 个元素是它"，没写到的自动是空指针。调用前必须检查两件事：编号没有越界，并且对应的指针不为空。

## 7. 永远不要相信用户给的东西

`write(1, 地址, 长度)` 里的地址是用户给的。如果他给一个内核地址，内核又照做了，那密码就被打印出来了。所以每个指针都要检查：

```c
bool user_ok(const void *p, size_t n, bool write)
{
    u64 addr = (u64)p, end = addr + n;

    if (end < addr || end > TASK_SIZE || !current->mm)
        return false;
```

`end < addr` 看起来不可能，其实是防**溢出**：如果 n 特别大，`addr + n` 会绕回到很小的数，骗过后面的比较。真实世界里有很多漏洞就是漏了这一句。

## 8. 对照 Linux

| 迷你内核 | Linux 7.3.11 |
|---|---|
| `syscall_entry` | [`entry_SYSCALL_64`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/arch/x86/entry/entry_64.S#L87) |
| `syscall_init` | [`登记入口地址`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/arch/x86/kernel/cpu/common.c#L2277) |
| `do_syscall` | [`do_syscall_64`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/arch/x86/entry/syscall_64.c#L84) |
| `user_ok` + 直接访问 | [`copy_from_user`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/include/linux/uaccess.h#L218) |
| `sys_getpid` | [`SYSCALL_DEFINE0(getpid)`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/kernel/sys.c#L999) |

入口的主干：

```asm
	swapgs
	movq	%rsp, PER_CPU_VAR(cpu_tss_rw + TSS_sp2)
	SWITCH_TO_KERNEL_CR3 scratch_reg=%rsp
	movq	PER_CPU_VAR(cpu_current_top_of_stack), %rsp

	pushq	$__USER_DS				/* pt_regs->ss */
	pushq	PER_CPU_VAR(cpu_tss_rw + TSS_sp2)	/* pt_regs->sp */
	pushq	%r11					/* pt_regs->flags */
	pushq	$__USER_CS				/* pt_regs->cs */
	pushq	%rcx					/* pt_regs->ip */
	pushq	%rax					/* pt_regs->orig_ax */
```

和我们逐行对应：存用户栈、换内核栈、拼 `pt_regs`。多出来的两处：

- `swapgs`：有很多个 CPU，每个都要有自己的"当前进程"。`gs` 寄存器指向本 CPU 的专用数据，`PER_CPU_VAR` 就是通过它访问的。
- `SWITCH_TO_KERNEL_CR3`：为了防御 Meltdown 漏洞，用户态平时看不到大部分内核页表，进来时才换上完整的。

**`SYSCALL_DEFINE3` 是什么？** Linux 里定义系统调用的写法：

```c
SYSCALL_DEFINE3(read, unsigned int, fd, char __user *, buf, size_t, count)
{
	return ksys_read(fd, buf, count);
}
```

数字 3 是参数个数，后面类型和名字用逗号隔开，成对出现。它展开成几层函数，负责从 `pt_regs` 里取出参数并转换类型。你可以直接把它读作 `long sys_read(unsigned int fd, char *buf, size_t count)`。宏本身在 [`syscalls.h`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/include/linux/syscalls.h#L234)。

## 9. 出错怎么告诉用户

内核返回负的错误码，例如 -2 表示文件不存在。C 标准库会把它转成大家熟悉的样子：函数返回 -1，错误码存进 `errno`。-4095 到 -1 之外的负数不算错误，因为 `mmap` 之类的调用可能返回很大的地址，看起来也像负数。

想看任意程序用了哪些系统调用：

```bash
strace -f echo hi 2>&1 | tail -5
```

## 10. 课后练习

```bash
./check.sh 13
```

1. 给迷你内核加一个系统调用，编号 500，返回开机以来的时钟次数 `jiffies`。
2. 为什么 `syscall` 之后不能指望 `rcx` 还是原来的值？

<details>
<summary>参考答案</summary>

1. 写一个 `static s64 sys_jiffies(ARGS) { return jiffies; }`，在表里加 `[500] = sys_jiffies,`。用户程序里照 `ulib.c` 的写法调用 `SC(500, 0, 0, 0)`。
2. CPU 用 `rcx` 存放返回地址，原来的值被覆盖了。

</details>

上一课：[第 12 课](../12_sync/README.md) ｜ 下一课：[第 14 课 文件系统](../14_vfs/README.md)
