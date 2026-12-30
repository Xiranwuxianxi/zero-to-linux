# 第 7 课：打印——内核的眼睛

写内核没有 IDE，没有弹窗，出了问题全靠打印。所以第一个框架就是 `printk`。
本课新增 [console.c](../../minilinux/kernel/console.c)、[printk.c](../../minilinux/kernel/printk.c)、[string.c](../../minilinux/kernel/string.c)。

## 1. 先看图

```mermaid
flowchart LR
    A["printk(&quot;pid=%d\n&quot;, 5)"] --> B[格式化<br/>变成 pid=5] --> C[控制台<br/>一个一个字符送出] --> D[串口芯片] --> E[你的终端]
```

分成两层：上层把数字变成文字，下层把文字送到硬件。以后想改成输出到屏幕，只要换下层。

## 2. 具体例子

```bash
cd /course/minilinux
make run LESSON=7
```

```text
十进制 42，负数 -7，十六进制 0xff
补零 [00042]，字符串 [abc   ]，字符 Z
kmain 的地址是 0xffffffff80106000
```

最后一行的地址以 `0xffffffff8` 开头，说明上一课"把内核放到高处"成功了。

<p align="center">
<img src="../images/07-serial-port.jpg" width="400" alt="电脑背面的 9 针串口"><br>
<sub>电脑背面的 9 针串口，标志是"10101"。数据一位接一位地送出去，所以叫"串"口。我们的内核就从这里（QEMU 模拟的）输出文字。<br>照片：Daniel beardsmore，公有领域，<a href="https://commons.wikimedia.org/wiki/File:Serial_interface_--_DE-9_socket.jpg">来源</a></sub>
</p>


## 3. 下层：和串口芯片说话

串口芯片（型号 8250/16550）占用 `0x3f8` 开始的 8 个端口。发送一个字符：

```c
void console_putc(char c)
{
    if (c == '\n')
        console_putc('\r');
    while (!(inb(COM1 + 5) & 0x20))     /* 状态寄存器第 5 位 = 可以发送了 */
        ;
    outb(COM1, c);
}
```

- 芯片比 CPU 慢得多，所以要先问"好了吗"，好了再发。这种反复询问的方式叫**轮询**。
- 换行时多发一个 `\r`：`\n` 让光标往下走一行，`\r` 让光标回到行首，老式终端把它们分成两个动作。

Linux 的同一个驱动：[`serial8250_tx_chars`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/drivers/tty/serial/8250/8250_port.c#L1695)。

## 4. 上层：把数字变成文字

内存里的整数 42 是二进制，屏幕需要字符 `'4'` 和 `'2'`。做法是反复除以 10：

```text
42 ÷ 10 = 4 余 2   →  '2'
 4 ÷ 10 = 0 余 4   →  '4'      倒过来就是 "42"
```

```c
    do {
        tmp[n++] = "0123456789abcdef"[v % base];
        v /= base;
    } while (v);
```

`"0123456789abcdef"[i]` 看着奇怪，其实字符串就是数组，所以可以直接取第 i 个字符。
用 `do ... while` 而不是 `while`，是为了让 0 也能输出一个 `'0'`。
换个 `base`，同一段代码就能输出十六进制。

Linux 的版本为了快，一次处理两位数字：[`number()`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/lib/vsprintf.c#L459)。

## 5. 参数个数不固定的函数

`printk` 可以带任意多个参数，这叫**可变参数**：

```c
int printk(const char *fmt, ...)
{
    char buf[256];
    va_list ap;
    va_start(ap, fmt);                              /* 从 fmt 后面开始取 */
    int len = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    ...
}
```

`va_arg(ap, int)` 每次取出下一个参数，并当作 int 看待。函数自己**不知道**传进来几个、什么类型，全靠格式串里的 `%d`、`%s` 来推断。所以格式串写错，就会读到垃圾。

声明里有一句 `__attribute__((format(printf, 1, 2)))`，它让编译器帮忙核对格式串和参数，写错了编译时就报警。

## 6. panic：无法继续时怎么办

内核自己出错时没有人能救它，继续跑可能弄坏硬盘上的数据。所以正确的做法是：说清楚原因，然后停下来。

```c
#define BUG_ON(cond) do { if (cond) panic("BUG: %s:%d: %s\n", __FILE__, __LINE__, #cond); } while (0)
```

`__FILE__` 和 `__LINE__` 会被换成文件名和行号，`#cond` 把条件本身变成字符串。于是报错时直接看到是哪一行的哪个条件。

## 7. 对照 Linux

| 迷你内核 | Linux 7.3.11 |
|---|---|
| `printk` | [`printk`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/include/linux/printk.h#L511) → [`_printk`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/kernel/printk/printk.c#L2498) |
| `vsnprintf` | [`vsnprintf`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/lib/vsprintf.c#L2864) |
| 直接写串口 | 先存进缓冲区 [`vprintk_store`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/kernel/printk/printk.c#L2269)，再由 [`console_flush_all`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/kernel/printk/printk.c#L3341) 送到每个控制台 |

最大的区别是**先存后发**。`printk` 可能在任何地方被调用，包括中断里。串口很慢，等它发完会拖累整个系统，所以 Linux 先把消息放进内存里的环形缓冲区，再找机会送出去。`dmesg` 命令看到的就是这个缓冲区。

Linux 的消息还分等级：`pr_err` 是错误，`pr_info` 是普通信息，见 [`kern_levels.h`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/include/linux/kern_levels.h#L11)。等级不够的可以不显示在屏幕上。

## 8. 课后练习

```bash
./check.sh 7        # 在 /course 下运行
```

再试着改迷你内核：

1. 给 `printk` 加一个 `%b`，按二进制输出。需要改几行？
2. `buf` 只有 256 字节，打印更长的内容会怎样？会不会越界？

<details>
<summary>参考答案</summary>

1. 在 `switch` 里加两三行：
   ```c
   case 'b':
       put_num(&o, va_arg(ap, u32), 2, width, pad, false);
       break;
   ```
   还要把 `put_num` 里的 `tmp[24]` 改大到 65，因为 64 位数用二进制最多有 64 个字符。
   在 `demo` 里加一句 `printk("%b\n", 10);`，应该看到 `1010`。
2. 不会越界，`put` 在写之前检查了长度，多出来的部分被丢掉。

</details>

上一课：[第 6 课](../06_boot/README.md) ｜ 下一课：[第 8 课 中断与时钟](../08_interrupts/README.md)
