# 第 4 课：C 语言（下）——内核里的写法

学过 C 的人第一次看内核，常常卡在一些课本里不讲的写法上。这一课把它们一次讲清，以后遇到就不怕了。

## 1. 先看图：一个链表串起所有东西

```mermaid
flowchart LR
    H((链表头)) --> A
    subgraph T1[进程 1]
        A[node]
        A1[pid=1]
    end
    A --> B
    subgraph T2[进程 2]
        B[node]
        B1[pid=2]
    end
    B --> H
```

课本上的链表是"节点里放数据"。内核反过来：**数据里放节点**。为什么这么做，怎么从节点找回数据，是本课的重点。先从简单的开始。

## 2. 位运算：一个整数当 64 个开关用

硬件的寄存器经常是"第 0 位管这个，第 1 位管那个"。

| 写法 | 作用 | 例子 |
|---|---|---|
| `1 << n` | 只有第 n 位是 1 的数 | `1 << 3` = 8 |
| `v \| (1 << n)` | 打开第 n 位 | |
| `v & ~(1 << n)` | 关掉第 n 位。`~` 是每一位取反 | |
| `v & (1 << n)` | 看第 n 位是不是 1 | 非 0 就是 |
| `v ^ (1 << n)` | 翻转第 n 位 | 第 9 课的核心 |

迷你内核的页表标志就是这么定义的：

```c
#define PTE_P   (1UL << 0)          /* 存在 */
#define PTE_W   (1UL << 1)          /* 可写 */
```

`UL` 表示这是 64 位无符号数。写 `1 << 40` 是错的，因为 1 默认是 32 位的 int，移 40 位就移没了。

**对齐**也靠位运算。"把 x 向上凑成 4096 的倍数"：

```c
(x + 4095) & ~4095
```

4096 是 2 的 12 次方，它的倍数低 12 位全是 0。先加 4095 保证不会变小，再把低 12 位清零。

<p align="center">
<img src="../images/04-core-memory.jpg" width="360" alt="32×32 的磁芯存储器"><br>
<sub>看得见的"位"：早期的磁芯内存。32×32 个小磁环，每个磁环存 1 位，整块一共 1024 位，也就是 128 字节。<br>照片：Konstantin Lanzet，<a href="https://creativecommons.org/licenses/by-sa/3.0/">CC BY-SA 3.0</a>，<a href="https://commons.wikimedia.org/wiki/File:KL_CoreMemory.jpg">来源</a></sub>
</p>


## 3. 宏：编译之前的文字替换

```c
#define PAGE_SIZE 4096
#define MIN(a, b) ((a) < (b) ? (a) : (b))
```

编译器正式工作前，会先把 `PAGE_SIZE` 替换成 4096。带参数的宏看起来像函数，但它只是**替换文字**，所以：

- 每个参数都要加括号。不加的话，`#define DOUBLE(x) x * 2` 遇到 `DOUBLE(1 + 2)` 会变成 `1 + 2 * 2`，得 5。
- 参数可能被算两次。`MIN(i++, 10)` 会让 i 加两次。

多行的宏常包一层 `do { ... } while (0)`。它只执行一次，目的是让整个宏像一条普通语句，后面加分号、放在 `if` 后面都不出错。

条件编译也是预处理的一部分：

```c
#if LESSON >= 9
    page_alloc_init();
#endif
```

条件不成立时，中间的代码**根本不存在**，编译器看不到。Linux 用同样的办法，让同一份源码既能跑在手表上，也能跑在超级计算机上。

## 4. static 和 inline

- 函数或全局变量前面加 `static`：只有本文件能用，别的文件看不见，不会撞名字。
- `static inline`：建议编译器把函数体直接展开在调用处，省掉调用的开销。很短的函数放在头文件里时常这么写。

## 5. 函数指针：把“怎么做”存进变量

函数也有地址，也能存起来：

```c
int twice(int x) { return x * 2; }

int (*op)(int) = twice;     /* op 是指针，指向“收一个 int、返回 int”的函数 */
op(21);                     /* 调用它，得到 42 */
```

读这种声明，从名字开始往外看：`op` → `(*op)` 是个指针 → `(int)` 指向收 int 的函数 → 前面的 `int` 是返回值。

把一组函数指针放进结构体，就成了内核最重要的设计手法：

```c
struct file_operations {
    ssize_t (*read)(struct file *f, char *buf, size_t n);
    ssize_t (*write)(struct file *f, const char *buf, size_t n);
};
```

磁盘文件、键盘、管道各自填一张这样的表。上层只管调用 `f->fops->read(...)`，不用关心对面是什么。这就是"一切皆文件"的实现方式。Linux 的原版在 [`include/linux/fs.h:1921`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/include/linux/fs.h#L1921)。

学过 Java 或 Python 的，可以把它理解为用 C 手工实现的"接口"。

## 6. container_of：从零件找到整机

回到开头的图。内核里需要排队的东西成百上千种，如果每种都写一遍链表太浪费。所以内核只有一种节点：

```c
struct list_head {
    struct list_head *next, *prev;
};
```

谁想排队，就在自己身上装一个：

```c
struct task {
    int pid;
    struct list_head node;
};
```

链表代码只认识 `list_head`，什么都能串。问题来了：遍历时手上拿的是 `node` 的地址，怎么得到 `task`？

**看例子**：假设某个 task 从地址 1000 开始。`pid` 占 4 字节，为了对齐又空了 4 字节，所以 `node` 在 1008。反过来，知道 `node` 在 1008，减去 8 就是 task 的起点。这个 8 对每个 task 都一样，编译器知道它是多少：

```c
#define offsetof(type, member) __builtin_offsetof(type, member)

#define container_of(ptr, type, member) \
    ((type *)((char *)(ptr) - offsetof(type, member)))
```

逐步拆开：

1. `(char *)(ptr)`：先转成"指向 1 个字节"的指针。否则减 8 会变成减 8 个节点。
2. `- offsetof(type, member)`：退回到结构体的开头。
3. `(type *)`：告诉编译器，这里是一个完整的结构体。

行尾的 `\` 表示宏在下一行继续。

再看 Linux 的版本 [`include/linux/container_of.h:19`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/include/linux/container_of.h#L19)：

```c
#define container_of(ptr, type, member) ({				\
	static_assert(__same_type(*(ptr), typeof_member(type, member)) || \
		      __same_type(*(ptr), void),			\
		      "pointer type mismatch in container_of()");	\
	(type *)((void *)(ptr) - offsetof(type, member)); })
```

最后一行和我们的一样。多出来的两样东西：

- `({ ... })` 是 GCC 的扩展：大括号里可以写好几条语句，最后一条的值就是整个式子的值。
- `static_assert` 在编译时检查类型。传错了指针，编译就会失败，而不是运行时莫名其妙地崩溃。

> 源码注释里写着：新代码优先用 `container_of_const`，它能保留 `const`。旧代码里仍然大量使用 `container_of`，所以必须认识。

## 7. 内核链表的四个动作

打开 [minilinux/include/list.h](../../minilinux/include/list.h)，它和 [`include/linux/list.h:165`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/include/linux/list.h#L165) 的写法相同。

**插入**：在 prev 和 next 之间塞进 n，改四根指针。

```c
static inline void __list_add(struct list_head *n, struct list_head *prev, struct list_head *next)
{
    next->prev = n;
    n->next = next;
    n->prev = prev;
    prev->next = n;
}
```

这是**循环**链表：空链表的头指向自己。好处是插入和删除不用判断"是不是第一个"。

**遍历**：

```c
struct task *t;
list_for_each_entry(t, &all_tasks, node)
    printf("%d\n", t->pid);
```

它是一个展开成 `for` 循环的宏，每一步都用 `container_of` 从节点找回结构体。

如果循环里要**删除**当前节点，必须用 `list_for_each_entry_safe`。因为删掉以后就找不到下一个了，要提前记住。

## 8. 出错处理：返回负数和 goto

内核函数的约定：成功返回 0 或正数，失败返回**负的错误码**，例如 `-ENOMEM`（内存不够）、`-EINVAL`（参数不对）。

内核里还常见 `goto`，用来统一收拾残局：

```c
    a = kmalloc(100);
    if (!a)
        return -ENOMEM;
    b = kmalloc(200);
    if (!b)
        goto free_a;
    return 0;

free_a:
    kfree(a);
    return -ENOMEM;
```

申请了三四样东西时，每个失败的地方都要把前面的还回去。用 `goto` 跳到末尾按相反的顺序释放，比层层嵌套的 `if` 清楚。这是少数大家公认应该用 `goto` 的场合。

## 9. 几个一见就懵的符号

| 写法 | 意思 |
|---|---|
| `volatile` | 这个变量可能被别人（中断、硬件）改掉，每次都要真的去内存里读 |
| `__init` | 只在开机时用一次的函数，用完内存会收回 |
| `__user` | 这个指针来自用户程序，不能直接信任 |
| `likely(x)` / `unlikely(x)` | 告诉编译器哪种情况更常见，方便优化，不影响结果 |
| `EXPORT_SYMBOL(f)` | 允许内核模块使用函数 f |
| `READ_ONCE` / `WRITE_ONCE` | 保证只读或只写一次，防止编译器自作聪明 |
| `BUG_ON(x)` | x 成立说明内核自己有 bug，立刻报告 |

内核代码的排版要求写在 [`coding-style.rst`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/Documentation/process/coding-style.rst#L18)：用 Tab 缩进，宽度 8。

## 10. 课后练习

[practice.c](practice.c) 有 7 个函数，都是后面真的会用到的：

```bash
./check.sh 4
```

思考题：

1. 如果把 `node` 移到 `struct task` 的第一个成员，`container_of` 减去的是多少？还需要它吗？
2. 为什么不能在 `list_for_each_entry` 里直接 `kfree(t)`？

<details>
<summary>参考答案</summary>

1. 减 0，数值上不变。但仍然应该写 `container_of`，因为以后有人调整成员顺序时，不会悄悄出错。
2. 循环的下一步要读 `t->node.next`，而 t 已经释放，读到的可能是垃圾。要用 `_safe` 版本。

</details>

上一课：[第 3 课](../03_c_basics/README.md) ｜ 下一课：[第 5 课 机器、汇编与链接](../05_machine/README.md)
