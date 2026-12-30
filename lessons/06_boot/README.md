# 第 6 课：启动——从按下电源到第一行 C 代码

从这一课开始写内核。本课新增 [boot.S](../../minilinux/kernel/boot.S) 和 [main.c](../../minilinux/kernel/main.c)，一共一百多行，终点是在屏幕上看到 `Hello from my kernel!`。

## 1. 先看图

```mermaid
flowchart LR
    A[通电] --> B[固件 BIOS/UEFI<br/>检查硬件] --> C[引导程序 GRUB<br/>把内核读进内存] --> D[汇编入口<br/>建页表，进 64 位] --> E[C 入口<br/>逐个初始化框架] --> F[1 号进程<br/>第一个用户程序]
```

启动就是**接力**：每一棒只做必要的事，然后把 CPU 交给下一棒。

<p align="center">
<img src="../images/06-bios-chip.jpg" width="480" alt="从主板插座上取下的 BIOS 芯片"><br>
<sub>从主板上拔下来的 BIOS 芯片。通电后 CPU 执行的第一批指令就存在这里，断电也不会丢。<br>照片：Tremaster，<a href="https://creativecommons.org/licenses/by-sa/3.0">CC BY-SA 3.0</a>，<a href="https://commons.wikimedia.org/wiki/File:Bios_chip-2011-04-11.jpg">来源</a></sub>
</p>


## 2. 具体例子：512 字节也能启动

最老的规矩很简单：BIOS 把硬盘的第一个扇区（512 字节）读到地址 `0x7c00`，如果最后两个字节是 `0x55 0xAA`，就跳过去执行。

[mbr.S](mbr.S) 就是一个完整的引导扇区。运行：

```bash
/course/lessons/06_boot/run.sh
```

屏幕上会出现 `512 bytes is enough to boot!`。没有操作系统，没有 C 库，只有你和 CPU。

Linux 也保留着这个标志：[`arch/x86/boot/header.S:241`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/arch/x86/boot/header.S#L241)。

512 字节装不下一个内核，所以现实中它只负责把更大的引导程序（例如 GRUB）读进来，再由 GRUB 读内核。第 19 课会亲手拼一块这样的硬盘。现在先让 QEMU 扮演引导程序，把注意力放在内核上。

## 3. 为什么启动这么绕

有两个历史包袱：

1. **CPU 要兼容 1978 年的软件**。刚通电时它假装自己是 16 位的老芯片，要一步步切换到 32 位、64 位。
2. **先有鸡还是先有蛋**。C 代码需要栈，64 位模式需要页表，而这些都得先有人准备好。准备它们的代码只能用汇编。

QEMU 替我们完成了 16 位到 32 位那段，直接从 32 位开始。

## 4. 地址的三种样子

启动代码里最难的是地址，先把它理清：

| 名称 | 从哪开始 | 用途 |
|---|---|---|
| 物理地址 | `0x100000`（1MB） | 内存条上的真实位置 |
| 直接映射 | `0xffff888000000000` | 加上这个数，就能访问任意物理内存 |
| 内核代码 | `0xffffffff80000000` | 内核自己的函数和变量 |

**为什么把内核放那么高？** 因为低处要留给用户程序，每个程序都喜欢从 `0x400000` 附近开始。内核躲在最高处，切换进程时只换低的一半，互不打扰。

**翻译**由页表完成：CPU 每次访问内存，都先查表，把虚拟地址换成物理地址。原理第 10 课细讲，现在只要知道：我们要先填一张表，让上面三种地址都指向同一块物理内存。

## 5. boot.S 逐段讲

**① 报上名来**

```asm
    .section .note.pvh, "a", @note
    .align 4
    .long 4                     /* 名字长度，"Xen" 加结尾的 0 */
    .long 8                     /* 内容长度 */
    .long 18                    /* 类型 18 = 32 位物理入口地址 */
    .asciz "Xen"
    .quad pvh_start
```

这是一条写在 ELF 文件里的"说明"，QEMU 看到它就知道入口在哪。这个约定叫 PVH，Linux 里有完全相同的一条：[`arch/x86/platform/pvh/head.S:312`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/arch/x86/platform/pvh/head.S#L312)，对应的入口是 [`arch/x86/platform/pvh/head.S:57`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/arch/x86/platform/pvh/head.S#L57)。

**② 填页表**

```asm
    movl $(boot_pdpt_low + 3),  boot_pml4               /* 第 0 项；3 = 存在 + 可写 */
    movl $(boot_pdpt_low + 3),  boot_pml4 + 273*8       /* 0xffff888000000000 对应第 273 项 */
    movl $(boot_pdpt_high + 3), boot_pml4 + 511*8       /* 0xffffffff80000000 对应第 511 项 */
```

顶级页表有 512 项，每项 8 字节。填了三项，正好对应上面三种地址。

第 0 项很容易漏：打开分页的那一瞬间，`rip` 还是低地址，没有这一项，下一条指令就取不到了。

```asm
    movl $boot_pd, %edx
    movl $0x83, %eax            /* 0x80 = 这一项直接管 2MB 的大页 */
1:  movl %eax, (%edx)
    addl $8, %edx
    addl $0x200000, %eax
    cmpl $(boot_pd + 4096), %edx
    jne 1b                      /* 512 项 × 2MB = 1GB */
```

这是一个循环：第 0 项管 0-2MB，第 1 项管 2-4MB……一共 1GB。

**③ 四步进入 64 位**

| 步骤 | 做什么 | 为什么 |
|---|---|---|
| `cr4` 第 5 位 | 打开 PAE | 64 位页表格式的前提 |
| `cr3` | 填顶级页表的物理地址 | 告诉 CPU 表在哪 |
| `EFER` | 允许 64 位模式 | 用 `rdmsr`/`wrmsr` 读写的特殊寄存器 |
| `cr0` 最高位 | 打开分页 | 到这一步才真正生效 |

顺序不能乱，这是 CPU 手册规定的。Linux 自解压代码里的同一段：[`arch/x86/boot/compressed/head_64.S:239`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/arch/x86/boot/compressed/head_64.S#L239)。

**④ 跳进 C**

```asm
    lgdt boot_gdt_ptr
    ljmp $0x10, $start64

    .code64
start64:
    ...
    movq $boot_stack_top, %rsp  /* C 函数需要栈 */
    movq $kmain, %rax
    call *%rax
```

`ljmp` 换上 64 位的代码段。然后设置栈，跳到高地址的 `kmain`。第一个参数 `rdi` 里是 QEMU 给的启动信息，里面写着内存有多大、initramfs 在哪，第 9 课和第 14 课会用。

## 6. 第一行 C

```c
static void demo(void *unused)
{
    const char *s = "Hello from my kernel!\r\n";

    while (*s)
        outb(0x3f8, *s++);      /* 往串口送一个字节，就会显示在终端上 */
    finish();
}
```

没有 `printf`，因为没有操作系统来提供它。`outb` 往**端口**写一个字节，`0x3f8` 是第一个串口，QEMU 把它接到了你的终端。

`finish` 往端口 `0x604` 写 `0x2000`，这是 QEMU 模拟的电源开关。

运行：

```bash
cd /course/minilinux
make run LESSON=6
```

## 7. 对照 Linux

| 迷你内核 | Linux 7.3.11 |
|---|---|
| `pvh_start` | [`pvh_start_xen`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/arch/x86/platform/pvh/head.S#L57)，普通引导走 [`header.S 的 _start`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/arch/x86/boot/header.S#L245) |
| `start64` | [`startup_64`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/arch/x86/kernel/head_64.S#L38) |
| `kmain` | [`start_kernel`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/init/main.c#L1000) |

`start_kernel` 是 Linux 真正的 C 入口，读一读它的开头：

```c
	local_irq_disable();
	early_boot_irqs_disabled = true;
	...
	boot_cpu_init();
	page_address_init();
	pr_notice("%s", linux_banner);
	setup_arch(&command_line);
```

先关中断，因为处理中断的表还没建好；然后打印版本号；然后初始化和 CPU 架构有关的部分。往下几十行，全是 `xxx_init()`，每一行就是一个框架。我们的 `kmain` 是它的缩小版。

Linux 的末尾是 [`rest_init`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/init/main.c#L694)：创建 1 号进程，然后自己变成空闲进程。第 11 课会做同样的事。

> 多出来的部分主要在做什么？解压自己（内核是压缩存放的）、把自己搬到随机地址（防攻击）、启动其他 CPU 核心、支持几十年来的各种引导方式。

## 8. 课后练习

1. 把 `mbr.S` 里的文字改成你的名字，重新运行。文字最多能有多长？
2. 把 `boot.S` 里 `movl $(boot_pdpt_low + 3), boot_pml4` 这一行注释掉再运行，会发生什么？为什么？
3. 直接映射为什么是第 273 项？用 `0xffff888000000000` 算一算。

<details>
<summary>参考答案</summary>

1. 总共 512 字节，减去最后 2 个标志字节、前面的代码和结尾的 0，大约能放 480 字节。超过以后 `.org 510` 会报错。
2. BIOS 的文字之后，内核什么都没输出，QEMU 就退出了（因为加了 `-no-reboot`，否则会反复重启）。打开分页后，下一条指令的地址查不到，触发异常；而异常处理的表还没有，CPU 只能复位，这叫 triple fault。记得改回来。
3. 顶级下标是地址的第 39 到 47 位：`(0xffff888000000000 >> 39) & 511 = 273`。

</details>

上一课：[第 5 课](../05_machine/README.md) ｜ 下一课：[第 7 课 打印](../07_printk/README.md)
