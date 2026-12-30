# 第 3 课：C 语言（上）

Linux 内核绝大部分是用 C 写的。这一课从零开始，讲到能看懂普通的 C 代码；下一课讲内核里特有的写法。
没学过任何编程语言也可以看，但每段代码一定要自己敲一遍、运行一遍。

<p align="center">
<img src="../images/03-dennis-ritchie.jpg" width="260" alt="Dennis Ritchie"><br>
<sub>C 语言的作者 Dennis Ritchie，摄于 2011 年。20 世纪 70 年代初，他在贝尔实验室设计了 C，并和 Ken Thompson 一起用它重写了 Unix。<br>照片：Denise Panyik-Dale，<a href="https://creativecommons.org/licenses/by/2.0">CC BY 2.0</a>，<a href="https://commons.wikimedia.org/wiki/File:Dennis_Ritchie_2011.jpg">来源</a></sub>
</p>


## 1. 先看图：代码怎么变成程序

```mermaid
flowchart LR
    A[hello.c<br/>人写的文字] -- 编译 --> B[hello.o<br/>机器指令，还缺零件] -- 链接 --> C[hello<br/>能运行的程序]
    L[别的 .o 文件<br/>和库] --> C
```

CPU 只认识机器指令。**编译器**把 C 代码翻译成机器指令，**链接器**把多个文件拼成一个程序。我们用的编译器叫 `gcc`，它两步都能做。

## 2. 第一个程序

新建 `/tmp/hello.c`：

```c
#include <stdio.h>

int main(void)
{
    printf("Hello, %d\n", 42);
    return 0;
}
```

```bash
gcc -Wall -o /tmp/hello /tmp/hello.c && /tmp/hello
```

逐行看：

- `#include <stdio.h>`：把 `stdio.h` 的内容插到这里，里面说明了 `printf` 长什么样。
- `int main(void)`：定义一个**函数**，名字是 `main`。`int` 表示它会交回一个整数，`void` 表示不需要参数。程序从 `main` 开始执行。
- `{ }` 包住函数的内容，每条语句以 `;` 结尾。
- `printf(...)`：打印。`%d` 是占位符，会换成后面的 42；`\n` 是换行。
- `return 0;`：结束，把 0 交回去。对程序来说 0 表示成功。

`-Wall` 让编译器把可疑的地方都指出来，永远加上它。

## 3. 变量和类型

变量是一块有名字的内存。**类型**决定这块内存多大，以及怎么理解里面的内容。

```c
int count = 10;         /* 整数，4 字节 */
char c = 'A';           /* 字符，1 字节，存的其实是数字 65 */
unsigned char b = 255;  /* 无符号：0 到 255 */
long big = 1L << 40;    /* 在 64 位 Linux 上是 8 字节 */
```

1 个字节有 8 个二进制位。有符号的 `char` 能表示 -128 到 127，`unsigned char` 能表示 0 到 255。

超出范围会怎样？`unsigned char b = 255; b = b + 1;` 之后 `b` 是 0，像汽车里程表转了一圈。内核里很多漏洞都是这么来的，第 13 课会遇到一个。

内核不喜欢"`int` 到底几个字节"这种不确定，所以自己定义了明确的名字：`u8`、`u16`、`u32`、`u64`，数字是位数，`u` 表示无符号。见 [minilinux/include/types.h](../../minilinux/include/types.h)。

## 4. 十六进制

写底层代码到处是 `0x...`。它是十六进制：0-9 后面接 a-f，逢 16 进 1。

用它的唯一原因是**一位十六进制正好等于四位二进制**：

```text
0x2f  =  0010 1111  =  2×16 + 15  =  47
0x1000 = 4096，正好是一页内存的大小
```

地址、标志位用十六进制写，一眼就能看出每一位是什么。

## 5. 判断和循环

```c
if (count > 5) {
    printf("大\n");
} else {
    printf("小\n");
}

for (int i = 0; i < 3; i++)         /* i 依次是 0 1 2 */
    printf("%d\n", i);

while (count > 0)                   /* 条件成立就一直做 */
    count--;                        /* 减 1 */

switch (c) {                        /* 按值分情况 */
case 'A':
    printf("是 A\n");
    break;                          /* 不写 break 会继续往下执行 */
default:
    printf("别的\n");
}
```

- 在 C 里，**0 是假，其他都是真**。所以 `while (n--)` 的意思是：n 不为 0 就继续，同时减 1。
- `==` 是比较，`=` 是赋值。`if (a = 1)` 永远成立，是经典错误。
- `&&` 是"并且"，`||` 是"或者"，`!` 是"不"。`a && b` 在 a 为假时根本不会去看 b，内核常用这点：`if (p && p->size > 0)`。
- `条件 ? 甲 : 乙` 是缩写：条件成立取甲，否则取乙。

## 6. 函数

```c
int add(int a, int b)
{
    return a + b;
}
```

调用 `add(1, 2)` 时，1 和 2 会被**复制**到 a 和 b。函数里改 a，外面的变量不受影响。那想改外面的变量怎么办？这就需要指针。

函数必须先声明再使用。只写 `int add(int a, int b);`（没有大括号）叫**声明**，告诉编译器"有这么个东西，在别处定义"。头文件 `.h` 里放的主要就是声明。

## 7. 指针：本课最重要的一节

内存像一排编了号的格子，每个格子放 1 个字节，编号就是**地址**。**指针就是存着地址的变量**。

```text
地址      内容
0x1000   [ 42 ]   ← int a = 42;
0x2000   [0x1000] ← int *p = &a;     p 里存的是 a 的地址
```

```c
int a = 42;
int *p = &a;        /* &a = a 的地址。p 的类型是“指向 int 的指针” */
printf("%d\n", *p); /* *p = 顺着地址找到那个格子，得到 42 */
*p = 7;             /* 往那个格子里写，a 变成了 7 */
```

`*` 有两种意思：在声明里表示"这是个指针"，在使用时表示"顺着地址过去"。

现在能让函数修改外面的变量了：把地址交给它。

```c
void set_zero(int *x)
{
    *x = 0;
}
set_zero(&a);
```

**空指针** `NULL` 表示"没有指向任何东西"。顺着它访问，程序会被内核结束，也就是著名的 segmentation fault（段错误）。内核怎么发现并处理的，第 10 课和第 15 课会亲手做出来。

## 8. 数组和指针

```c
int a[3] = { 10, 20, 30 };
int *p = a;             /* 数组名用在这里，就是第一个元素的地址 */
```

`p + 1` 是**下一个元素**的地址，不是地址加 1：int 占 4 字节，所以地址其实加了 4。于是：

> `a[i]` 和 `*(a + i)` 完全相同。

数组不记得自己有多长，访问 `a[100]` 编译器也不会拦你，程序会读到或改坏别的数据。所以传数组时，总要另外传一个长度。

## 9. 字符串

C 没有专门的字符串类型。字符串就是**以数值 0 结尾的字符数组**：

```text
"hi"  →  'h' 'i' 0      一共 3 个字节
```

所以遍历字符串这样写：

```c
size_t strlen(const char *s)
{
    size_t n = 0;

    while (s[n])        /* 遇到 0 就停 */
        n++;
    return n;
}
```

这是迷你内核里的真实代码（[string.c](../../minilinux/kernel/string.c)）。`const` 表示"保证不通过这个指针改内容"，`size_t` 是表示大小用的无符号整数。

一种很常见的紧凑写法：`*d++ = *s++`。拆开是：把 s 指向的字符放到 d 指向的地方，然后两个指针各往后走一格。

## 10. 结构体

把相关的数据放在一起：

```c
struct task {
    int pid;
    char name[16];
};

struct task t = { .pid = 1, .name = "init" };
struct task *p = &t;

t.pid = 2;          /* 通过变量访问用 . */
p->pid = 3;         /* 通过指针访问用 -> ，等于 (*p).pid */
```

`.pid = 1` 这种写法叫指定初始化，没写到的成员自动是 0。内核里到处都是它。

内核里描述一个进程的就是结构体 [`include/linux/sched.h:835`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/include/linux/sched.h#L835)，只是成员多了几百个。

## 11. 动态内存

大小在运行时才知道的数据，要临时申请：

```c
#include <stdlib.h>

int *a = malloc(100 * sizeof(int));     /* 要 400 字节 */
if (!a)
    return 1;                           /* 可能要不到，必须检查 */
a[0] = 1;
free(a);                                /* 用完必须还 */
```

忘了 `free` 叫内存泄漏；还了以后继续用，叫"释放后使用"，是最危险的一类错误。内核里对应的是 `kmalloc` 和 `kfree`，第 9 课会自己写一个。

## 12. 出错了怎么查

- **编译错误**：只看**第一条**，后面的往往是它引起的。冒号里的数字是行号。
- **运行时崩溃**：编译时加 `-g`，用调试器看停在哪：

```bash
gcc -g -Wall -o /tmp/a /tmp/a.c
gdb -batch -ex run -ex bt /tmp/a        # 运行，崩溃后打印调用过程
```

- **结果不对**：在可疑的地方加 `printf`，看变量是不是你以为的值。

## 13. 课后练习

打开 [practice.c](practice.c)，里面有 5 个函数等你写。写完在课程根目录运行：

```bash
./check.sh 3
```

结果有四种：`[通过]`、`[未通过]`（会告诉你得到什么、应该是什么）、`[出错了]`（崩溃或死循环）、`[还没写]`。
实在想不出来，再看 [answer.c](answer.c)。看完关掉，自己重写一遍。

思考题：

1. `char s[] = "linux"; sizeof(s)` 是多少？`strlen(s)` 是多少？
2. 为什么 `void swap(int a, int b)` 不可能交换成功？

<details>
<summary>参考答案</summary>

1. `sizeof` 是 6，包含结尾的 0；`strlen` 是 5。
2. a 和 b 只是复制进来的副本，交换的是副本，外面的变量没有变。要传地址。

</details>

上一课：[第 2 课](../02_shell/README.md) ｜ 下一课：[第 4 课 C 语言（下）](../04_c_for_kernel/README.md)
