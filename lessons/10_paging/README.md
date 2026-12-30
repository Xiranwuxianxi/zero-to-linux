# 第 10 课：虚拟内存——给每个程序一个独立的世界

本课新增 [vm.c](../../minilinux/kernel/vm.c)。这是整个内核里最精巧的部分，值得多花时间。

## 1. 先看图

```mermaid
flowchart LR
    subgraph A[进程 A]
        VA[0x400000]
    end
    subgraph B[进程 B]
        VB[0x400000]
    end
    VA -- A 的页表 --> P1[物理页 1]
    VB -- B 的页表 --> P2[物理页 2]
    KA[内核地址] -- 两边相同 --> P3[内核的物理页]
```

## 2. 具体例子

```bash
cd /course/minilinux && make run LESSON=10
```

```text
地址空间 A 的 0x400000：我是 A
地址空间 B 的 0x400000：我是 B
同一个虚拟地址，物理地址分别是 0x1d4000 和 0x1d6000
```

同一个地址，读出来的内容却不一样。这就是虚拟内存。

## 3. 为什么需要它

如果程序直接使用物理地址：

- 两个程序都想用 `0x400000`，冲突。
- 程序 A 的一个野指针，就能改坏程序 B 甚至内核。
- 程序要 1GB，就必须立刻给 1GB，哪怕它只用 1MB。

在中间加一层翻译，三个问题一起解决。翻译由 CPU 里的硬件（MMU）自动完成，内核只负责**填表**。

<p align="center">
<img src="../images/10-atlas.jpg" width="560" alt="曼彻斯特大学的 Atlas 计算机，1963 年"><br>
<sub>曼彻斯特大学的 Atlas，摄于 1963 年 1 月。它最早实现了分页的虚拟内存，今天每台电脑和手机都在用同样的思路。<br>照片：Iain MacCallum，<a href="https://creativecommons.org/licenses/by/3.0">CC BY 3.0</a>，<a href="https://commons.wikimedia.org/wiki/File:University_of_Manchester_Atlas,_January_1963.JPG">来源</a></sub>
</p>


## 4. 页表：四级目录

最直接的想法是用一个大数组，下标是虚拟页号，内容是物理页号。但 48 位地址有 2 的 36 次方页，每个进程的表要 512GB，不可能。

程序实际只用到很少的地址，所以改成**树**，没用到的分支就不建：

```text
虚拟地址（48 位有效）
| 9 位 | 9 位 | 9 位 | 9 位 |  12 位   |
  第4级  第3级  第2级  第1级   页内偏移

cr3 → 第4级表[下标] → 第3级表[下标] → 第2级表[下标] → 第1级表[下标] → 物理页
```

每张表正好一页：512 项 × 8 字节 = 4096。9 位正好能表示 0-511。这不是巧合，是设计出来的。

每一项的低位和高位是标志，中间是下一级的物理地址：

| 位 | 名称 | 0 的时候 |
|---|---|---|
| 0 | 存在 | 一访问就触发缺页异常 |
| 1 | 可写 | 写入会触发缺页异常 |
| 2 | 用户可访问 | 用户态访问会触发缺页异常 |
| 63 | 不可执行 | （为 1 时）不能当作代码运行 |

## 5. walk：自己走一遍这棵树

```c
pte_t *walk(pte_t *pgd, u64 va, bool alloc)
{
    pte_t *table = pgd;

    for (int shift = 39; shift > 12; shift -= 9) {
        pte_t *e = &table[va >> shift & 511];       /* 每级用 9 位做下标 */

        if (!(*e & PTE_P)) {
            void *page = alloc ? get_free_page() : NULL;
            if (!page)
                return NULL;
            *e = __pa(page) | PTE_P | PTE_W | PTE_U;
        }
        table = __va(PTE_ADDR(*e));
    }
    return &table[va >> 12 & 511];
}
```

- `shift` 依次是 39、30、21，取出前三级的下标。
- 遇到不存在的分支，就要一页新的当作下级表。
- **表里存的是物理地址**，因为 CPU 查表时不可能再去翻译。而 C 代码只能用虚拟地址，所以用 `__va` 换一下，这就是第 6 课"直接映射"的用处。
- 返回的是最后一级表项的**地址**，调用者可以读它，也可以改它。

改完表项要执行 `invlpg`。CPU 会把翻译结果缓存起来（叫 **TLB**），不清掉的话，它还会用旧的。

## 6. 按需分配：先答应，用到再给

程序申请 1MB，内核只在本子上记一笔"这段地址归它"，这一笔叫 **VMA**（一段虚拟内存区域）。真正的内存一页也没给。

等程序第一次碰到其中某个地址：

```mermaid
flowchart TB
    A[访问地址] --> B{页表里有吗}
    B -- 有，权限也对 --> OK[直接访问，内核不参与]
    B -- 没有或权限不对 --> C[CPU 触发缺页异常]
    C --> D{在某个 VMA 里吗<br/>权限允许吗}
    D -- 不 --> E[段错误，结束程序]
    D -- 是，第一次用 --> F[给一页清零的内存]
    D -- 是，写共享的只读页 --> G[复制一份，写时复制]
    F --> H[重新执行那条指令]
    G --> H
```

所以**缺页不一定是错误**，它更多时候是内核偷懒的手段。程序完全感觉不到。

对应的函数是 `handle_mm_fault`，情况一：

```c
    if (!(*e & PTE_P)) {                    /* 情况一：第一次碰到，给一页新的 */
        void *page = get_free_page();
        if (!page)
            return -ENOMEM;
        return map_page(mm->pgd, addr, __pa(page), vma_prot(v));
    }
```

为什么一定要清零？那一页可能刚被别的程序用过，里面也许有密码。

## 7. 写时复制：fork 的秘密

第 15 课的 `fork` 要复制整个进程。如果真的把内存全抄一遍，太慢，而且多半白抄，因为子进程往往马上就去运行别的程序了。

巧妙的做法：

1. 父子共用同一批物理页，把两边的页表项都改成**只读**，引用计数加 1。
2. 谁先写，谁触发缺页。
3. 内核一看：VMA 说可写，表项却是只读，明白了，这是写时复制。于是抄一页给它，改成可写。
4. 如果引用计数是 1，说明另一方已经不用了，连抄都不用抄，直接改成可写。

代码是 `handle_mm_fault` 的情况二，不到十行。

## 8. 对照 Linux

| 迷你内核 | Linux 7.3.11 |
|---|---|
| `struct mm_struct` | [`mm_struct`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/include/linux/mm_types.h#L1179)，也有一个 [`pgd`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/include/linux/mm_types.h#L1206) |
| `struct vma` | [`vm_area_struct`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/include/linux/mm_types.h#L923) |
| 缺页入口 | [`do_user_addr_fault`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/arch/x86/mm/fault.c#L1216) |
| `handle_mm_fault` | [`handle_mm_fault`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/mm/memory.c#L6909) → [`handle_pte_fault`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/mm/memory.c#L6579) |
| 情况一 | [`do_anonymous_page`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/mm/memory.c#L5481) |
| 情况二 | [`do_wp_page`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/mm/memory.c#L4417)，wp = write protect |
| 标志位 | [`_PAGE_BIT_PRESENT`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/arch/x86/include/asm/pgtable_types.h#L10) |

连函数名都一样，因为我们就是照着它起的。

> 多出来的部分：VMA 用树来存放，几千个也能很快找到；多个线程同时缺页时的加锁；2MB 和 1GB 的大页；把文件直接映射进内存；内存不够时换出到硬盘。

## 9. 课后练习

```bash
./check.sh 10
```

第三题 `translate` 就是用软件模拟 MMU，做完它，你就真的懂页表了。

1. 一个进程只用了 1 页内存，它的页表至少要几页？
2. `vm_init` 里有一句 `kernel_pgd[0] = 0;`，如果去掉，空指针访问会怎样？

<details>
<summary>参考答案</summary>

1. 4 页：四级表各一页。
2. 低地址仍然映射着物理内存，内核里的空指针会悄悄读写物理地址 0 附近，不报错，错误会在很久以后以奇怪的方式出现。去掉映射后，会立刻缺页并停下来。

</details>

上一课：[第 9 课](../09_memory/README.md) ｜ 下一课：[第 11 课 进程与调度](../11_scheduler/README.md)
