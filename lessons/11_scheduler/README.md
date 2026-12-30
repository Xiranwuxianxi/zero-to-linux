# 第 11 课：进程与调度——一个 CPU 怎么同时做很多事

本课新增 [sched.c](../../minilinux/kernel/sched.c) 和 [switch.S](../../minilinux/kernel/switch.S)。

## 1. 先看图

```mermaid
flowchart LR
    Q[就绪队列<br/>想运行的进程] -- 挑一个 --> R[正在运行]
    R -- 时间用完 --> Q
    R -- 要等东西，去睡觉 --> S[睡眠]
    S -- 等的东西来了 --> Q
    R -- 结束 --> Z[僵尸<br/>等父进程来收]
```

## 2. 具体例子

```bash
cd /course/minilinux && make run LESSON=11
```

```text
pid 2 和 pid 3 抢 CPU 2 秒，b 的权重是 a 的两倍
  worker-a：权重 1024，用了 67 个时钟周期
  worker-b：权重 2048，用了 134 个时钟周期
```

两个 worker 都是死循环，从不主动让出 CPU，结果却按 1:2 分到了时间。这一课就是解释怎么做到的。

<p align="center">
<img src="../images/11-ibm-7094.jpg" width="480" alt="IBM 7094 的操作台"><br>
<sub>IBM 7094 的操作台。60 年代，麻省理工学院的分时系统 CTSS 就运行在这一系列机器上：CPU 轮流为每个人服务一小会儿，几十个人都觉得自己独占了整台机器。<br>照片：ArnoldReinhold，<a href="https://creativecommons.org/licenses/by-sa/3.0">CC BY-SA 3.0</a>，<a href="https://commons.wikimedia.org/wiki/File:IBM_7094_console2.agr.JPG">来源</a></sub>
</p>


## 3. 进程是什么

**程序**是硬盘上的文件，**进程**是正在运行的程序。同一个程序可以有好几个进程。

内核用一个结构体代表一个进程，里面记着恢复它所需的一切：

```c
struct task_struct {
    u64  ksp;               /* 被切走时的内核栈位置 */
    int  state;             /* 就绪、睡眠、僵尸 */
    int  pid;
    void *stack;            /* 自己的内核栈 */
    u64  vruntime;          /* 虚拟运行时间 */
    struct mm_struct *mm;   /* 自己的地址空间 */
    struct file *files[NR_OPEN];    /* 打开的文件 */
    ...
};
```

**每个进程都有自己的内核栈**。因为它可能在内核里执行到一半时被切走，那些局部变量和返回地址都在栈上，必须原样留着。

## 4. 切换：全课最神奇的 15 行

```asm
switch_to:                      /* rdi = prev，rsi = next */
    pushq %rbp
    pushq %rbx
    pushq %r12
    pushq %r13
    pushq %r14
    pushq %r15
    movq %rsp, (%rdi)           /* prev->ksp = 现在的栈 */
    movq (%rsi), %rsp           /* 换到 next 的栈，从这一行起就是另一个进程了 */
    popq %r15
    ...
    popq %rbp
    ret                         /* 返回地址也是从 next 的栈上取的 */
```

慢动作：

1. A 调用 `switch_to(A, B)`，返回地址被压进 A 的栈。
2. 保存 6 个寄存器到 A 的栈。其他寄存器编译器已经当作"会丢"来处理了（第 5 课的调用约定）。
3. 把 `rsp` 记进 A 的结构体，换成 B 的。
4. 现在栈是 B 的，弹出来的是 **B 当初存的**寄存器。
5. `ret` 弹出的是 **B 当初**的返回地址。于是 B 从它上次调用 `switch_to` 的地方继续。

A 觉得自己只是调用了一个函数，过了好久才返回。

**从没运行过的新进程怎么办？** 它没有"上次"。那就给它**伪造**一个：在新栈上摆好 6 个寄存器和一个返回地址，看起来就像刚被切走。见 `kthread_run`。

## 5. 选谁：vruntime

最简单的是轮流，每人一段。但有的进程更重要，应该多分一些。

Linux 的想法很巧妙：给每个进程一块**走得快慢不同的表**。权重大的表走得慢。每次都挑**表上时间最少**的来运行。

```c
    current->vruntime += 1024 * 1024 / current->weight;
```

```text
权重 1024：每跑一个周期，表走 1024
权重 2048：每跑一个周期，表走 512
```

要让两块表齐头并进，权重 2048 的就得跑两倍的时间。公平性自动成立，不需要另外计算配额。

两个细节：

- 睡了很久的进程，表停在很早以前。直接让它跑，它会独占 CPU 很久。所以唤醒时要把它的表拨到大家的水平：`MAX(t->vruntime, min_vruntime)`。
- 没有任何进程想运行时，轮到 0 号**空闲进程**，它只做一件事：`hlt`，省电。

## 6. 什么时候换人

| 时机 | 例子 |
|---|---|
| 自愿 | 要等键盘输入，主动调用 `schedule()` |
| 被迫 | 时钟中断发现它跑得太多了 |

被迫的情况叫**抢占**，多亏第 8 课的时钟才能做到：

```text
时钟中断 → sched_tick 发现有人的 vruntime 更小 → need_resched = true
        → 中断处理快结束时调用 schedule() → 换人
```

所以死循环也霸占不了机器。

## 7. 进程的结束

`do_exit` 不能把自己彻底清理干净，因为它正站在自己的栈上，总不能把脚下的地板拆了。所以它只释放大部分东西，然后把状态改成**僵尸**，剩下的栈和结构体由父进程来收。

留着僵尸还有一个用途：保存退出码，让父进程知道它是成功还是失败。

如果父进程先结束了，孤儿就交给 1 号进程收养。这就是为什么 1 号进程必须一直活着，它一退出，内核就会 panic。

## 8. 对照 Linux

| 迷你内核 | Linux 7.3.11 |
|---|---|
| `struct task_struct` | [`task_struct`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/include/linux/sched.h#L835) |
| `switch_to` | [`__switch_to_asm`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/arch/x86/entry/entry_64.S#L177) |
| `schedule` | [`__schedule`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/kernel/sched/core.c#L7173) → [`context_switch`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/kernel/sched/core.c#L5510) |
| `pick_next_task` | [`pick_eevdf`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/kernel/sched/fair.c#L1189) |
| `sched_tick` | [`sched_tick`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/kernel/sched/core.c#L5818) |
| 记账 | [`update_curr`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/kernel/sched/fair.c#L2225) |
| `cpu_idle` | [`rest_init 的最后一行`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/init/main.c#L745) |

打开 `__switch_to_asm`，你会看到同样的 6 个 `pushq`、换 `rsp`、6 个 `popq`。

**选谁**的规则，Linux 更进一步，现在用的算法叫 EEVDF。源码注释说得很清楚，它看两个条件：

1. 进程必须"有资格"：它得到的 CPU 时间没有超过应得的份额。
2. 在有资格的里面，选**虚拟截止时间**最早的。

和我们的区别是多了截止时间。要求"每次只跑一小会儿，但要快点轮到我"的进程（例如播放声音），截止时间更近，会更早被选中，而总时间仍然公平。

`rq` 是 run queue，每个 CPU 核心一个。进程存在一棵按截止时间排序的红黑树里，几千个进程也能很快挑出来，我们则是从头到尾找一遍。

> 多出来的部分：在多个核心之间平衡负载；实时进程有单独的规则；用 cgroup 给一组进程限额，容器就靠它。

## 9. 课后练习

```bash
./check.sh 11
```

1. `struct task_struct` 里的 `ksp` 为什么必须是第一个成员？
2. 把 `sched_tick` 最后的 `if` 和它下面设置 `need_resched` 的那行一起注释掉，演示会变成什么样？

<details>
<summary>参考答案</summary>

1. `switch.S` 里直接写 `(%rdi)`，即结构体开头偏移 0 的位置。换了位置，汇编也得跟着改。Linux 会自动生成偏移量，写成 `TASK_threadsp(%rdi)`。
2. 演示卡住，永远不会结束。时钟照样在走，但时间片用完后没人要求换人：worker-a 独占 CPU 2 秒，直到 `demo` 睡醒，`wake_up_process` 要求换一次人。这时 worker-b 和 `demo` 的虚拟时间都是 0，worker-b 排在前面，被选中后就再也不放手，`demo` 没有机会设置 `stop`。一个死循环就能让整台机器停摆，这就是抢占要解决的问题。

</details>

上一课：[第 10 课](../10_paging/README.md) ｜ 下一课：[第 12 课 同步](../12_sync/README.md)
