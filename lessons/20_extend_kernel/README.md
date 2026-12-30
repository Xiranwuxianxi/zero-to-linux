# 第 20 课：改造内核——写模块，加系统调用

到这里你已经会用真正的内核了。这一课开始**改**它。

## 1. 先看图

```mermaid
flowchart LR
    subgraph 方法一：内核模块
        A[hello.c] --> B[hello.ko] -- insmod --> K1[运行中的内核]
    end
    subgraph 方法二：改源码
        C[kernel/sys.c] --> D[重新编译] --> K2[新的内核]
    end
```

| | 模块 | 改源码 |
|---|---|---|
| 要重启吗 | 不用，随时装卸 | 要 |
| 适合 | 驱动、文件系统 | 新的系统调用、改核心逻辑 |

## 2. 写一个模块

代码在 [distro/module/hello/hello.c](../../distro/module/hello/hello.c)，约 80 行，做出一个 `/dev/hello`：读它得到一句话，写它就换掉这句话。

```bash
cd /course/distro
./5-build-module.sh         # 编译
./3-make-rootfs.sh          # 把模块装进系统
./run.sh rootfs
```

在系统里：

```bash
insmod /lib/modules/hello.ko
cat /dev/hello
echo changed > /dev/hello
cat /dev/hello
rmmod hello
dmesg | tail -2
```

## 3. 模块代码逐段讲

**① 入口和出口**

```c
module_init(hello_init);
module_exit(hello_exit);
MODULE_LICENSE("GPL");
```

模块没有 `main`。加载时运行 `hello_init`，卸载时运行 `hello_exit`。出口必须把入口登记过的东西**全部撤销**，否则内核会留着指向已经消失的代码的指针，下次调用就崩溃。

`MODULE_LICENSE` 不是摆设：不声明 GPL 兼容的许可证，很多内核函数不让你用。

**② 登记设备**

```c
static struct miscdevice hello_dev = {
	.minor = MISC_DYNAMIC_MINOR,
	.name  = "hello",
	.fops  = &hello_fops,
	.mode  = 0666,
};
```

`misc_register` 会分配编号，并让 `/dev/hello` 自动出现。`fops` 就是写了好几课的那张函数表。

**③ 读：和用户内存打交道**

```c
	ret = simple_read_from_buffer(buf, n, pos, msg, msg_len);
```

这个帮手函数做的，正是第 16 课练习 `read_from` 的事：从 `*pos` 开始复制、移动位置、到末尾返回 0。

**④ 写**

```c
	char tmp[MSG_MAX];

	if (n > MSG_MAX)
		return -EINVAL;
	if (copy_from_user(tmp, buf, n))    /* 返回没抄成功的字节数，0 才是全部成功 */
		return -EFAULT;

	mutex_lock(&msg_lock);
```

- **先检查长度**。漏掉它，用户写 1000 字节就会冲掉内核栈，这是最经典的漏洞。
- `buf` 带有 `__user` 标记，必须用 `copy_from_user`，不能直接 `memcpy`。
- 用互斥锁，因为可能有几个进程同时读写。不用自旋锁，因为复制用户内存可能缺页，缺页可能要睡觉（第 12 课）。这里更进一步，先抄到临时数组，拿着锁的时间更短。

**⑤ 编译**

```make
obj-m := hello.o
```

一行就够，其余交给内核自己的编译系统。模块必须用**同一份**内核的配置和头文件编译，换个内核版本通常就不能加载，内核会核对版本信息。

## 4. 加一个系统调用

内核里原本没有的功能，现在由你来加：`mysum(a, b)`，编号 548。

```bash
./syscall/apply.sh          # 修改源码，会显示改了哪里
./1-build-kernel.sh         # 重新编译。改了系统调用表，很多文件都要重编
./3-make-rootfs.sh
./run.sh rootfs
```

在系统里运行 `syscall-test`：

```text
内核算出来：42
```

再看 `dmesg | tail -1`，有内核留下的记录。

[apply.sh](../../distro/syscall/apply.sh) 只改了两个地方。

**登记编号**，在 [`syscall_64.tbl`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/arch/x86/entry/syscalls/syscall_64.tbl#L443) 末尾加一行：

```text
548	64	mysum			sys_mysum
```

**写实现**，放在 [`kernel/sys.c`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/kernel/sys.c#L999)：

```c
SYSCALL_DEFINE2(mysum, long, a, long, b)
{
	pr_info("mysum: pid %d (%s) 计算 %ld + %ld\n",
		task_tgid_vnr(current), current->comm, a, b);
	return a + b;
}
```

编译时，脚本会读那张表，自动生成分发用的 `switch` 语句。`current` 是"正在运行的进程"，和迷你内核里的同名变量一样。

做完后还原：`./syscall/apply.sh undo`，再重新编译。

> 实际工作中，加系统调用是最后的选择，因为一旦发布就要永远维护。通常会用设备文件、`/proc`、`/sys` 或现有的接口来代替。

## 5. 模块写错了会怎样

模块运行在内核态，没有保护。一个空指针就会触发 **oops**，内核打印出错现场。读 oops 要看三处：

1. 第一行：什么错误，访问了什么地址。
2. `RIP:` 出错的函数名加偏移，例如 `hello_read+0x12/0x40 [hello]`。
3. `Call Trace:` 一层层是谁调用的。

所以永远在虚拟机里试验。

<p align="center">
<img src="../images/20-first-bug.jpg" width="480" alt="1947 年的值班日志，上面贴着一只飞蛾"><br>
<sub>1947 年，哈佛 Mark II 计算机的值班日志。工作人员在继电器里找到一只飞蛾，把它贴在本子上，写道："第一个真正被找到的 bug"。<br>照片：美国海军水面作战中心，公有领域，<a href="https://commons.wikimedia.org/wiki/File:First_Computer_Bug,_1947.jpg">来源</a></sub>
</p>


## 6. 课后练习

1. 给 `hello` 模块加一个计数：每次读取时加 1，并显示在 `dmesg` 里。计数需要加锁吗？
2. 把 `hello_write` 里的长度检查去掉，编译时会发生什么？
3. （挑战）写一个模块，创建 `/proc/hello`，内容是所有进程的编号和名字。提示：搜索 `proc_create_single` 和 `for_each_process`。

<details>
<summary>参考答案</summary>

1. 需要。可以放在已有的锁里面，或者用原子类型：`static atomic_t count;`、`atomic_inc_return(&count)`。
2. 编译不会报错。但往里写 1000 字节（`head -c 1000 /dev/zero > /dev/hello`）时会失败，`dmesg` 里出现 `Buffer overflow detected (128 < 1000)!`。因为编译器知道 `tmp` 有多大，`copy_from_user` 会先核对，拦下了这次越界。不要依赖它：如果缓冲区是一个长度不明的指针，这项检查就不起作用。
3. 核心代码：
   ```c
   static int show(struct seq_file *m, void *v)
   {
   	struct task_struct *t;

   	rcu_read_lock();
   	for_each_process(t)
   		seq_printf(m, "%d %s\n", task_pid_nr(t), t->comm);
   	rcu_read_unlock();
   	return 0;
   }
   ```
   入口里 `proc_create_single("hello", 0444, NULL, show);`，出口里 `remove_proc_entry("hello", NULL);`。

</details>

上一课：[第 19 课](../19_disk/README.md) ｜ 下一课：[第 21 课 网络](../21_network/README.md)
