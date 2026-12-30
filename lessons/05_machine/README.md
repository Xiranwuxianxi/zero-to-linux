# 第 5 课：机器、汇编与链接

内核有很少的一部分（开机、切换进程、进出内核）C 语言做不到，必须用汇编。
本课不求会写很多汇编，只求看到第二部分那几十行时，每一行都明白。

## 1. 先看图

```mermaid
flowchart LR
    subgraph CPU
        RIP[rip：下一条指令在哪]
        R[通用寄存器<br/>rax rbx rcx ... r15]
        RSP[rsp：栈顶在哪]
    end
    CPU <-- 按地址读写 --> MEM[(内存<br/>指令、数据、栈)]
```

CPU 一直在重复三个动作：从 `rip` 指的地方取一条指令 → 执行 → `rip` 指向下一条。
**寄存器**是 CPU 内部的小格子，每个 8 字节，数量很少，速度极快。

记住这一点：**一个程序的全部现场 = 寄存器的值 + 内存的内容**。只要把寄存器存下来，以后再放回去，程序就能从断开的地方继续，它自己毫无察觉。中断和进程切换全靠这一点。

<p align="center">
<img src="../images/05-cpu-die.jpg" width="480" alt="Intel 80486DX2 芯片内部"><br>
<sub>打开封装的 Intel 80486DX2。中间是芯片本体，上面有一百多万个晶体管，寄存器和运算电路都在里面；四周的细线把它和外面的针脚连起来。<br>照片：Matt Britt，<a href="https://creativecommons.org/licenses/by-sa/3.0/">CC BY-SA 3.0</a>，<a href="https://commons.wikimedia.org/wiki/File:80486dx2-large.jpg">来源</a></sub>
</p>


## 2. 具体例子：看一段 C 变成什么

```bash
cat > /tmp/a.c <<'EOF'
long add(long a, long b)
{
    return a + b * 4;
}
EOF
gcc -O1 -c -o /tmp/a.o /tmp/a.c && objdump -d /tmp/a.o
```

会看到类似的两行：

```asm
lea    (%rdi,%rsi,4),%rax
ret
```

第一个参数在 `rdi`，第二个在 `rsi`，结果放进 `rax`，然后返回。

## 3. 汇编语法（AT&T 写法）

Linux 用的是 AT&T 写法，规则只有几条：

| 写法 | 意思 |
|---|---|
| `movq %rax, %rbx` | 把 rax 复制到 rbx。**源在左，目标在右** |
| `$5` | 常数 5 |
| `(%rax)` | rax 里存的是地址，取那个地址里的内容 |
| `8(%rax)` | 地址是 rax + 8 |
| `(%rdi,%rsi,4)` | 地址是 rdi + rsi × 4 |
| 指令末尾的 `b w l q` | 操作 1、2、4、8 个字节 |

常见指令：

| 指令 | 作用 |
|---|---|
| `mov` | 复制 |
| `add`、`sub`、`and`、`or`、`xor` | 运算，结果存在右边那个。`xorl %eax, %eax` 是把 eax 清零的惯用写法 |
| `lea` | 只算地址，不读内存，常拿来做简单算术 |
| `cmp` + `je` / `jne` | 比较，然后相等 / 不相等就跳转 |
| `jmp` | 直接跳转 |
| `push` / `pop` | 压栈 / 出栈 |
| `call` / `ret` | 调用函数 / 返回 |

`1:` 这样的数字是临时标签，`jne 1b` 表示往回（backward）跳到最近的 `1:`，`1f` 表示往前。

## 4. 栈

栈是一块内存，后放进去的先拿出来，**从高地址往低地址长**。

```text
push %rax   →  rsp 减 8，把 rax 写到 rsp 指的地方
pop  %rax   →  从 rsp 指的地方读出来，rsp 加 8
call f      →  把“下一条指令的地址”压栈，然后跳到 f
ret         →  从栈上弹出一个地址，跳过去
```

看懂 `call` 和 `ret`，就能理解第 11 课最神奇的一步：**换掉 rsp，再执行 `ret`，就回到了另一个进程里**。

函数的局部变量也在栈上，所以函数返回之后，它们就作废了。

## 5. 调用约定

函数之间要商量好谁用哪些寄存器。x86-64 Linux 的规定：

| 用途 | 寄存器 |
|---|---|
| 前 6 个参数 | rdi、rsi、rdx、rcx、r8、r9 |
| 返回值 | rax |
| 被调用者必须保持原样 | rbx、rbp、r12、r13、r14、r15 |
| 调用之后可能变了 | 其余的 |

第三行很关键：第 11 课切换进程时，只需要保存这 6 个寄存器，因为其余的编译器已经当作"会丢"来处理了。

**系统调用**的约定略有不同：编号放 rax，参数放 rdi、rsi、rdx、**r10**、r8、r9。第 4 个不用 rcx，是因为 `syscall` 指令会把返回地址写进 rcx。

## 6. 在 C 里写汇编

```c
static inline void outb(u16 port, u8 v)
{
    asm volatile("outb %0, %1" : : "a"(v), "Nd"(port));
}
```

格式是 `asm("指令" : 输出 : 输入 : 会改坏什么);`

- `%0`、`%1` 依次代表后面列出的操作数。
- `"a"(v)`：把 v 放进 rax。`"D"` 是 rdi，`"S"` 是 rsi，`"d"` 是 rdx，`"c"` 是 rcx，`"r"` 是随便哪个寄存器，`"m"` 是内存。
- 输出前面加 `=`，例如 `"=a"(ret)`：执行完把 rax 存进 ret。
- 第三个冒号后面列出被悄悄改掉的东西。写 `"memory"` 表示内存也变了，让编译器别用旧的缓存值。
- `volatile`：不许删掉，也不许挪走。

漏写"改坏了什么"，是内联汇编最难查的错误：编译能过，偶尔出错。

## 7. 大小端

整数 `0x12345678` 占 4 个字节，在内存里怎么排？x86 是**小端**：低位在前。

```text
地址：  0    1    2    3
内容： 78   56   34   12
```

网络协议规定用大端，刚好相反。所以第 21 课会看到很多 `htons`（host to network）之类的转换。

## 8. 程序文件里有什么：ELF

编译出来的程序是 ELF 格式。看看它的内部：

```bash
gcc -static -o /tmp/hello /tmp/hello.c      # 第 3 课的 hello.c
readelf -lW /tmp/hello | head -20
```

`LOAD` 开头的几行最重要：**把文件里从 Offset 开始的一段，放到内存的 VirtAddr，权限是 R/W/E（读/写/执行）**。运行一个程序，就是照着这张表搬东西，然后跳到入口地址。第 15 课会自己写这个搬运工。

程序的内容按用途分成几节：

| 节 | 内容 |
|---|---|
| `.text` | 指令，只读可执行 |
| `.rodata` | 常量，例如字符串 |
| `.data` | 有初始值的全局变量 |
| `.bss` | 初始为 0 的全局变量，文件里不占空间，只记录大小 |

## 9. 链接脚本：内核要自己决定住在哪

普通程序放在哪个地址由系统安排。内核启动时没有别人帮忙，得自己说清楚，这份说明就是**链接脚本**。看 [minilinux/kernel.ld](../../minilinux/kernel.ld)：

```text
    . = 1M;
    .boot : { *(.boot) } :boot

    . = ALIGN(4096);
    . += KBASE;
    .text   : AT(ADDR(.text) - KBASE)   { *(.text .text.*) } :text
```

- `.` 是"当前地址"，像一支笔的位置，可以直接挪。
- `*(.text .text.*)`：把所有文件的代码节收集到这里。
- `. += KBASE`：从这里起，虚拟地址挪到很高的地方。
- `AT(...)`：实际**加载**的物理位置还在低处。为什么要分两个地址，下一课讲。

Linux 的链接脚本是 [`arch/x86/kernel/vmlinux.lds.S:42`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/arch/x86/kernel/vmlinux.lds.S#L42)，思路相同。

## 10. 课后练习

```bash
./check.sh 5
```

[practice.c](practice.c) 的最后一题，是不靠任何库，直接向内核请求写文件。做完它，你就和内核直接说上话了。

思考题：

1. `movq (%rax), %rbx` 和 `movq %rax, %rbx` 有什么区别？
2. 一个 100 万个元素的全局数组 `int a[1000000];`，会让程序文件变大 4MB 吗？

<details>
<summary>参考答案</summary>

1. 前者把 rax 当地址，取内存里的 8 个字节；后者直接复制 rax 的值。
2. 不会。没有初始值，放在 `.bss`，文件里只记录"需要 4MB 的 0"。

</details>

上一课：[第 4 课](../04_c_for_kernel/README.md) ｜ 下一课：[第 6 课 启动](../06_boot/README.md)
