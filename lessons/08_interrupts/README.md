# 第 8 课：中断、异常与时钟

到目前为止，内核只会从头跑到尾。真正的系统要能随时响应外界：键盘按下了、时间到了、程序出错了。
本课新增 [trap_entry.S](../../minilinux/kernel/trap_entry.S) 和 [trap.c](../../minilinux/kernel/trap.c)。

## 1. 先看图

```mermaid
sequenceDiagram
    participant P as 正在运行的代码
    participant C as CPU
    participant K as 内核的处理函数
    P->>P: 执行指令……
    C->>C: 时钟响了 / 除以零 / 缺页
    C->>K: 压栈保存位置，查 IDT 表，跳过去
    K->>K: 保存其余寄存器，处理，恢复寄存器
    K->>P: iretq，从断开的地方继续
```

## 2. 具体例子

```bash
cd /course/minilinux && make run LESSON=8
```

```text
断点：ip=0xffffffff8010603f
断点处理完，继续执行
过了 1 秒，时钟中断 100 次
过了 2 秒，时钟中断 200 次
```

演示代码的主体是 `hlt`，它让 CPU 停下来睡觉。是时钟每秒把它叫醒 100 次。

## 3. 为什么需要中断

想知道键盘有没有按下，一种办法是不停地去问，这样 CPU 什么也干不了。更好的办法是：你忙你的，有事我叫你。这就是**中断**。

三种情况走的是同一套机制：

| 名称 | 谁引起的 | 例子 |
|---|---|---|
| 异常 | 当前指令出了问题 | 除以零、缺页 |
| 中断 | 外部硬件 | 时钟、键盘、网卡 |
| 软中断指令 | 程序主动触发 | `int3` 断点 |

## 4. IDT：一张 256 行的电话簿

每种事件有一个编号（0-255）。内核准备一张表，第 n 行写着"n 号事件找谁处理"，这张表叫 **IDT**。

```c
struct idt_entry {              /* 一项 16 字节，格式由 CPU 规定 */
    u16 offset_low, selector;
    u8  ist, attr;
    u16 offset_mid;
    u32 offset_high, zero;
};
```

处理函数的地址被切成三段存放，又是历史包袱：格式从 16 位时代一路扩展过来。填写时用移位把它拆开：

```c
        .offset_low  = addr,            /* 存进 u16，自动只留低 16 位 */
        .offset_mid  = addr >> 16,
        .offset_high = addr >> 32,
```

最后用 `lidt` 指令告诉 CPU 表在哪。

编号 0-31 归 CPU 自己用，其中 14 是**缺页**，后面会反复见到它。

## 5. 入口：为什么必须用汇编

中断可能在**任意两条指令之间**发生，被打断的代码毫不知情。所以处理完之后，每个寄存器都必须和原来一模一样。C 编译器会随意使用寄存器，没法保证这一点，所以要用汇编先全部存起来。

CPU 会自动压 5 个值，剩下的由我们压：

```text
高地址  ss
        sp
        flags       } CPU 自动压栈
        cs
        ip
        err         } CPU 或我们压
        vec         } 我们压：是几号事件
        rdi ... r15 } PUSH_REGS 宏
低地址  ← rsp，这就是 struct pt_regs 的开头
```

这块内存的布局和 C 里的 `struct pt_regs` 完全对应。于是把 `rsp` 当作指针传给 C 函数，C 就能看到（甚至修改）被打断时的全部现场：

```asm
trap_common:
    PUSH_REGS
    cld
    movq %rsp, %rdi             /* 第一个参数 = 指向 pt_regs 的指针 */
    call trap_handler
```

返回时按相反的顺序弹出，最后执行 `iretq`，一次恢复 CPU 压的那 5 个值。

> 记住 `struct pt_regs`。系统调用、fork、exec、信号，全都是在修改这块保存下来的现场。Linux 的版本在 [`ptrace.h`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/arch/x86/include/asm/ptrace.h#L105)，成员顺序和我们的几乎一样。

**256 个小入口**：CPU 跳过来时不会说自己是几号，所以每个编号要有单独的入口，把编号压栈。用 `.rept 256` 让汇编器重复生成。有几种异常 CPU 会多压一个错误码，其余的我们补一个 0，让栈的形状保持一致。Linux 用的是同样的技巧：[`arch/x86/kernel/head_64.S:488`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/arch/x86/kernel/head_64.S#L488)。

## 6. 硬件中断：先过中断控制器

设备不直接连 CPU，而是连到**中断控制器**，由它排队、转发。我们用最老、最简单的 8259 芯片，要做三件事：

1. **改编号**。它默认用 8-15，和 CPU 异常撞车，所以改到 32-47。
2. **屏蔽**不需要的。
3. 每次处理完都要告诉它"收到了"，它才会发下一个：`outb(0x20, 0x20);`

漏掉第三步，中断只来一次就再也不来了，这是经典 bug。

<p align="center">
<img src="../images/08-intel-8259a.jpg" width="440" alt="Intel 8259A 中断控制器芯片"><br>
<sub>真实的 8259A，来自一台 PC XT。本课代码里写端口 <code>0x20</code>、<code>0xa0</code>，就是在和它说话。现在的电脑把它的功能集成进了别的芯片，但仍然兼容。<br>照片：Nixdorf，<a href="https://creativecommons.org/licenses/by-sa/3.0">CC BY-SA 3.0</a>，<a href="https://commons.wikimedia.org/wiki/File:Intel_8259A_IRQ_chip.JPG">来源</a></sub>
</p>


## 7. 时钟：系统的心跳

```c
    u16 div = 1193182 / HZ;     /* 时钟芯片每秒 1193182 次，数 div 次响一下 */
```

`HZ` 是 100，所以每 10 毫秒响一次。每响一次，`jiffies` 加 1。它就是内核的手表。

`jiffies` 声明成 `volatile`，因为它会在中断里被改掉。不加的话，编译器看到循环里没人改它，可能只读一次就再也不看了。

第 11 课会让时钟多做一件事：检查当前进程是不是跑太久了。没有时钟，一个死循环就能让整台机器失去响应。

## 8. 关中断

有些操作做到一半时不能被打断，就先把中断关掉：

```c
u64 flags = local_irq_save();       /* 记住原来的状态，然后关 */
...
local_irq_restore(flags);           /* 恢复原来的状态，不是直接打开 */
```

为什么是"恢复"而不是"打开"？因为调用你的人可能本来就关着中断，你擅自打开会害了他。

## 9. 对照 Linux

| 迷你内核 | Linux 7.3.11 |
|---|---|
| `trap_init` | [`trap_init`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/arch/x86/kernel/traps.c#L1661) |
| 填 IDT 表 | [`def_idts`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/arch/x86/kernel/idt.c#L84)，每行一个异常，一目了然 |
| 除以零 | [`exc_divide_error`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/arch/x86/kernel/traps.c#L380) |
| 缺页 | [`exc_page_fault`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/arch/x86/mm/fault.c#L1492) |
| `trap_handler` 的硬件部分 | [`common_interrupt`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/arch/x86/kernel/irq.c#L273) |
| `timer_irq` | [`tick_periodic`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/kernel/time/tick-common.c#L86) |

读一下 `common_interrupt`：

```c
DEFINE_IDTENTRY_IRQ(common_interrupt)
{
	struct pt_regs *old_regs = set_irq_regs(regs);
	...
	if (unlikely(!call_irq_handler(vector, regs)))
		apic_eoi();

	set_irq_regs(old_regs);
}
```

`DEFINE_IDTENTRY_IRQ` 是一个宏，展开后会生成函数头，并准备好 `regs` 和 `vector` 两个变量，所以它们看起来像凭空出现的。里面做的事和我们一样：按编号找到处理函数并调用，然后告诉中断控制器（现在叫 APIC）"收到了"。EOI 就是 End Of Interrupt。

> 多出来的部分：Linux 把中断处理分成两半。上半部只做最急的事，马上返回；费时的工作留给下半部慢慢做。第 21 课的网卡就是这样。

## 10. 课后练习

```bash
./check.sh 8
```

1. 把 `HZ` 改成 1000，会有什么好处和坏处？
2. 在 `demo` 里加一行 `*(volatile int *)0xdead000000 = 1;`，看看内核报告什么。
3. 为什么处理函数返回前，不能简单地用 `ret` 代替 `iretq`？

<details>
<summary>参考答案</summary>

1. 时间更精确，切换进程更及时；但每秒被打断 1000 次，更多 CPU 花在处理中断上。
2. 内核恐慌，显示"缺页"，出错地址是 `0xdead000000`。
3. `ret` 只弹出返回地址。`iretq` 还要一并恢复标志寄存器、代码段（决定处于内核态还是用户态）和栈。

</details>

上一课：[第 7 课](../07_printk/README.md) ｜ 下一课：[第 9 课 物理内存](../09_memory/README.md)
