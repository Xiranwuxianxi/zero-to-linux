# 第 9 课：物理内存——谁来分配

内核里每样东西都要占内存：进程、文件、缓冲区。这一课写两个分配器。
新增 [page_alloc.c](../../minilinux/kernel/page_alloc.c)（按页分配）和 [slab.c](../../minilinux/kernel/slab.c)（按字节分配）。

## 1. 先看图

```mermaid
flowchart TB
    A["kmalloc(20)：要一点点"] --> S[slab：把一页切成很多小块]
    B["alloc_pages(3)：要 8 页"] --> P
    S -- 用完了，再要一页 --> P[伙伴系统：管理所有的页]
    P --> M[(物理内存，每页 4096 字节)]
```

伙伴系统是批发商，slab 是零售商。

<p align="center">
<img src="../images/09-ddr4.jpg" width="440" alt="两条 8GB 的 DDR4 内存"><br>
<sub>两条 8 GB 的服务器内存。按 4 KB 一页来算，每条大约有 210 万页，内核要记住每一页归谁用。<br>照片：Dsimic，<a href="https://creativecommons.org/licenses/by-sa/4.0">CC BY-SA 4.0</a>，<a href="https://commons.wikimedia.org/wiki/File:Two_8_GB_DDR4-2133_ECC_1.2_V_RDIMMs.jpg">来源</a></sub>
</p>


## 2. 具体例子

```bash
cd /course/minilinux && make run LESSON=9
```

```text
内存：可用 126 MB，共 32273 页
要 1 页：物理页号 463；要 8 页：物理页号 464
空闲页 32273 -> 32264
还回去以后 32273，一页不少
kmalloc(20) 两次，地址相差 32 字节
释放后再要，拿到同一块
```

- 32273 - 1 - 8 = 32264，账是平的。
- 要 20 字节，实际给了 32 字节。为什么？往下看。

## 3. 为什么这么难

最简单的办法是从头往后发，发完为止。麻烦在于**归还**：还回来的地方零零散散，明明总共有 100 页空闲，却找不出连续的 8 页。这叫**碎片**。

好的分配器要同时做到：分得快、收得快、碎片少。

## 4. 伙伴系统

规定：每块的大小只能是 1、2、4、8……1024 页（2 的 0 到 10 次方，这个指数叫**阶**，order）。每一阶有一条空闲链表。

**分配**：没有刚好的，就把大的对半拆。要 1 页，但只有一块 8 页的：

```text
[        8        ]
[   4    ][   4   ]     后一半放进 4 页的链表
[ 2 ][ 2 ]              后一半放进 2 页的链表
[1][1]                  后一半放进 1 页的链表，前一半给你
```

```c
        while (o > order) {                 /* 太大就对半拆，后一半放回去 */
            o--;
            add_block(p + (1UL << o), o);
        }
```

**释放**：看看当初和自己拆开的另一半（**伙伴**）是不是也空着。是就合并，再看更大一级的伙伴，一路合上去。

伙伴在哪？这是整个算法最漂亮的地方：

```c
        u64 buddy = pfn ^ (1UL << order);   /* 伙伴：只有第 order 位不同 */
```

看例子，2 页一块时（order = 1）：

```text
第 4 块起点 100（二进制） ^ 010 = 110  →  伙伴从 6 开始
第 6 块起点 110          ^ 010 = 100  →  伙伴从 4 开始
```

异或一次就互相找到，不用搜索。合并后的起点是两者中靠前的那个，也就是把那一位清零：`pfn &= buddy`。

## 5. struct page：每页一张卡片

要知道一页是否空闲、几个人在用，得有地方记。内核给每个物理页配一个 `struct page`，全部排成一个数组 `mem_map`。于是：

> 物理地址 ÷ 4096 = 页号 = 数组下标

三种身份可以随时互换：`page_to_pfn`、`page_address`、`virt_to_page`。

这里又有一个鸡和蛋的问题：分配器还没开张，`mem_map` 自己放哪？直接放在内核后面的空地上，然后发放空闲页时跳过它。Linux 开机早期也有一个临时的简单分配器，叫 [memblock](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/mm/memblock.c)。

哪些地址真的有内存？引导程序会给一张表（`memmap`），里面有很多空洞，不能想当然。

## 6. slab：把一页切小

内核大量需要几十、几百字节的小东西，每次给一整页太浪费。

做法：准备 32、64、128……2048 这几种规格。要 20 字节，就从 32 字节那种里拿。拿一整页，切成 128 个 32 字节的小块，串成空闲链。

链表的指针放哪？**就放在空闲块自己里面**。反正它空着，不用白不用：

```c
            *(void **)(base + off) = freelist[i];   /* 空闲块的开头存“下一块在哪” */
            freelist[i] = base + off;
```

`*(void **)(地址)` 的意思是：把这个地址当成"存着一个指针的格子"来读写。

分配就是摘下第一块，释放就是插回最前面，都只要两三条指令。刚释放的那块下次最先被拿走，它很可能还在 CPU 缓存里，更快。这就是演示里"拿到同一块"的原因。

## 7. 对照 Linux

| 迷你内核 | Linux 7.3.11 |
|---|---|
| `struct page` | [`struct page`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/include/linux/mm_types.h#L80)，用 `union` 把体积压得很小，因为每一页都要有一个 |
| `free_area[]` | [`free_area`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/include/linux/mmzone.h#L1101) |
| `alloc_pages` | [`__rmqueue_smallest`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/mm/page_alloc.c#L1921) |
| 对半拆 | [`expand`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/mm/page_alloc.c#L1734) |
| `free_pages` | [`__free_one_page`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/mm/page_alloc.c#L953) |
| `kmalloc` | [`kmalloc`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/include/linux/slab.h#L1056) → [`slab_alloc_node`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/mm/slub.c#L4975) |

看 `expand` 的核心，和我们的循环对比：

```c
	while (high > low) {
		high--;
		size >>= 1;
		...
		__add_to_free_list(&page[size], zone, high, migratetype, false);
		set_buddy_order(&page[size], high);
```

`high` 是手上这块的阶，`low` 是需要的阶。每次对半分，把后一半 `&page[size]` 放进低一阶的链表。一模一样。

`kmalloc` 在 Linux 里多一个参数，说明"现在的处境"：

- [`GFP_KERNEL`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/include/linux/gfp_types.h#L371)：普通情况，内存不够时可以睡一会儿等别人释放。
- [`GFP_ATOMIC`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/include/linux/gfp_types.h#L370)：在中断里，绝不能睡，没有就立刻失败。

> 多出来的部分：把内存按区域（zone）和可移动性分类，减少碎片；每个 CPU 有自己的小仓库，避免互相排队；内存不够时把不常用的内容写回硬盘。

## 8. 课后练习

```bash
./check.sh 9
```

1. 释放时只有伙伴"空闲"还不够，代码里还检查了 `b->order != order`，为什么？
2. 在内核里 `kfree` 同一个地址两次，会发生什么？

<details>
<summary>参考答案</summary>

1. 伙伴可能已经被拆小，只有开头的一部分是空闲的。这时阶不同，不能合并。
2. 同一块会被串进空闲链两次，之后两个不同的使用者会拿到同一块内存，互相改坏对方的数据。这类漏洞叫 double free，Linux 有专门的调试选项来检查。

</details>

上一课：[第 8 课](../08_interrupts/README.md) ｜ 下一课：[第 10 课 虚拟内存](../10_paging/README.md)
