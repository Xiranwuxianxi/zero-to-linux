# 第 12 课：同步与等待——大家一起用时怎么不出乱子

本课新增 [sync.c](../../minilinux/kernel/sync.c)，不到一百行，但后面每一课都离不开它。

## 1. 先看图

```mermaid
sequenceDiagram
    participant A
    participant M as counter（内存）
    participant B
    M->>A: 读到 5
    Note over A: 时钟中断，换人
    M->>B: 读到 5
    B->>M: 写入 6
    Note over B: 换回 A
    A->>M: 写入 6
    Note over M: 加了两次，只多了 1
```

## 2. 具体例子

```bash
cd /course/minilinux && make run LESSON=12
```

```text
不加锁：应该是 400000，实际 200000（丢了一些）
加锁：应该是 400000，实际 400000
```

`counter++` 看起来是一步，其实是三步：读、加、写。中间被打断，就可能丢掉别人的结果。这种错误叫**竞态**（race condition）。它时有时无，加一句打印可能就消失了，是最难查的 bug。

## 3. 锁：一次只让一个人进

需要保护的那段代码叫**临界区**。进去前上锁，出来后开锁。

自己写一个锁，第一反应是：

```c
while (l->locked)       /* 有人就等 */
    ;
l->locked = 1;          /* 没人了，我占上 */
```

这是错的。检查和占用之间有空隙，两个 CPU 可能同时看到 0，同时进去。

所以需要 CPU 提供一种**一步完成、不可分割**的操作，叫**原子操作**：

```c
    while (__atomic_exchange_n(&l->locked, 1, __ATOMIC_ACQUIRE))
        asm volatile("pause");
```

`exchange` 写入 1，同时取回旧值，中间插不进任何人。取回 0，说明刚才没人，现在归我；取回 1，说明本来就有人，我写的 1 也没改变什么，继续等。

`__ATOMIC_ACQUIRE` 是给编译器和 CPU 看的：不许把临界区里的操作挪到上锁之前。它们为了更快，会偷偷调整读写的顺序，平时没影响，多核共享时就会出错。

<p align="center">
<img src="../images/12-semaphore.jpg" width="300" alt="铁路上的臂板信号机"><br>
<sub>铁路的臂板信号机，英文就叫 semaphore。一段轨道同时只能进一列火车，横臂挡住后来的。60 年代，Dijkstra 借用这个词，命名了编程里的"信号量"。<br>照片：Solomon203，<a href="https://creativecommons.org/licenses/by-sa/4.0">CC BY-SA 4.0</a>，<a href="https://commons.wikimedia.org/wiki/File:Railway_semaphore_signal_in_TRA_Xinwuri_Station_20131117.jpg">来源</a></sub>
</p>


## 4. 两种锁

| | 自旋锁 `spinlock` | 互斥锁 `mutex` |
|---|---|---|
| 拿不到时 | 原地转圈 | 去睡觉，让别人用 CPU |
| 适合 | 几十条指令的短操作 | 可能很久，例如读硬盘 |
| 在中断里 | 可以用 | 不可以，中断里不能睡觉 |

**拿着自旋锁绝对不能睡觉**。你睡了，别人还在转圈，可能永远等不到你。

为什么我们的自旋锁还要关中断？假设进程拿着锁时来了中断，中断处理函数也要这把锁，它就会永远转下去，因为锁的主人正被它压在下面。这叫**死锁**。所以中断里也会用到的锁，要用 `spin_lock_irqsave`。

另一种死锁：A 拿着锁 1 等锁 2，B 拿着锁 2 等锁 1。避免的办法是所有人按同样的顺序拿锁。

## 5. 等待队列：没有就先睡，有了叫醒我

读键盘时还没人按键，怎么办？转圈太浪费。做法是：把自己挂到"等键盘"的队列上，然后睡觉；键盘中断来了，再把队列里的人叫醒。

```c
#define wait_event(q, cond) do {            \
        u64 __f = local_irq_save();         \
        while (!(cond))                     \
            sleep_on(&(q));                 \
        local_irq_restore(__f);             \
    } while (0)
```

两个地方值得仔细想：

**为什么用 `while` 而不是 `if`？** 醒来时条件不一定还成立。也许同时叫醒了三个人，东西已经被别人先拿走了，所以要重新检查。

**为什么要关中断？** 看不关会怎样：

```text
检查：没有数据
                    ← 就在这时中断来了：数据到了，叫醒队列里的人（可队列是空的）
把自己挂上队列，睡觉     → 再也没人叫醒我
```

这叫**丢失唤醒**。检查和睡觉之间不能有空隙。

## 6. 对照 Linux

| 迷你内核 | Linux 7.3.11 |
|---|---|
| `spin_lock_irqsave` | [`spin_lock_irqsave`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/include/linux/spinlock.h#L386)，拿不到时进入 [`queued_spin_lock_slowpath`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/kernel/locking/qspinlock.c#L152) |
| `mutex_lock` | [`mutex_lock`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/kernel/locking/mutex.c#L314) |
| `wait_event` | [`___wait_event`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/include/linux/wait.h#L302) |
| `wake_up` | [`__wake_up`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/kernel/sched/wait.c#L144) |

看 Linux 怎么解决丢失唤醒。去掉处理信号的部分，核心是：

```c
	for (;;) {
		long __int = prepare_to_wait_event(&wq_head, &__wq_entry, state);

		if (condition)
			break;
		...
		cmd;
```

`cmd` 就是 `schedule()`。它没有关中断，而是**先**挂上队列、把状态改成睡眠，**再**检查条件。这样无论唤醒什么时候来，都能把状态改回就绪，随后的 `schedule()` 就不会真的睡下去。多核系统上关中断挡不住别的 CPU，所以必须用这种办法。

Linux 的自旋锁也更讲究：大家排成一队，先来先得，而且每个人只看自己面前的变量，不会一起去抢同一块内存。

> 还有一种常见的机制叫 RCU：读的人完全不加锁，写的人复制一份来改，等所有老读者都离开后再释放旧的。适合读多写少的场合，内核里用得极多，等你读真正的源码时再深入。

## 7. 课后练习

```bash
./check.sh 12
```

第一题会用 4 个线程同时加计数，锁写错了，结果就对不上。

1. 只有一个 CPU 时，自旋锁里的转圈有没有机会执行到？
2. 下面的代码有什么问题？
   ```c
   flags = spin_lock_irqsave(&lock);
   p = 从硬盘读一块数据();
   spin_unlock_irqrestore(&lock, flags);
   ```

<details>
<summary>参考答案</summary>

1. 正常情况下没有。中断已经关了，不会有别人插进来。如果真的转起来，说明同一段代码重复上锁，已经死锁了。
2. 读硬盘要等很久，期间会睡觉。拿着自旋锁、关着中断睡觉，整个系统都可能卡死。应该改用互斥锁。

</details>

上一课：[第 11 课](../11_scheduler/README.md) ｜ 下一课：[第 13 课 系统调用](../13_syscall/README.md)
