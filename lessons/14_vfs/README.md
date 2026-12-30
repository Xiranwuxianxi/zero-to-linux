# 第 14 课：文件系统——一切皆文件

本课新增 [vfs.c](../../minilinux/kernel/vfs.c) 和 [ramfs.c](../../minilinux/kernel/ramfs.c)。

## 1. 先看图

```mermaid
flowchart TB
    U["用户：read(fd, buf, n)"] --> T[进程的文件表<br/>fd 是下标]
    T --> F[struct file<br/>读到哪了]
    F --> I[struct inode<br/>文件本身]
    D[struct dentry<br/>名字和目录树] --> I
    F -- "f->fops->read" --> W{是哪种文件}
    W --> R[ramfs：内存里的内容]
    W --> C[控制台：键盘和屏幕]
    W --> P[管道：另一个进程]
    W --> E[ext4：硬盘]
```

中间这一层叫 **VFS**（虚拟文件系统）。上面的程序不知道下面是什么，下面的实现也不关心谁在用。

## 2. 具体例子

```bash
cd /course/minilinux && make run LESSON=14
```

```text
initramfs：解开 16 个文件
/hello.txt（41 字节）：你好，这个文件来自 initramfs。
/tmp/note：写进去的内容
写 /dev/console 就是写屏幕
打开不存在的文件：失败，错误码 -2
```

往内存文件里写，和往屏幕上写，用的是同一个函数 `vfs_write`。

## 3. 为什么要有三个结构体

初学者最困惑的就是 `file`、`dentry`、`inode` 看起来都像"文件"。用图书馆来比喻：

| 结构体 | 比喻 | 保存什么 |
|---|---|---|
| `inode` | 书本身 | 类型、大小、内容 |
| `dentry` | 目录卡片 | 名字，以及它在目录树里的位置 |
| `file` | 一次借阅 | 读到第几页、能不能写 |

必须分开，因为它们的数量关系不同：

- 同一本书可以有几张卡片（一个文件多个名字，即硬链接）。
- 同一本书可以同时被几个人借，各自读到不同的位置。

**文件描述符** `fd` 只是进程自己那张表的下标。所以 A 进程的 3 号和 B 进程的 3 号毫无关系。

## 4. 核心就一行

```c
ssize_t vfs_read(struct file *f, char *buf, size_t n)
{
    if ((f->flags & O_ACCMODE) == O_WRONLY)
        return -EBADF;
    if (!f->fops || !f->fops->read)
        return ...;
    return f->fops->read(f, buf, n);
}
```

最后一行通过函数指针，跳到真正的实现。这就是第 4 课讲的"用 C 写的接口"。

再看 Linux 的 [`vfs_read`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/fs/read_write.c#L556)：

```c
	if (!(file->f_mode & FMODE_READ))
		return -EBADF;
	if (!(file->f_mode & FMODE_CAN_READ))
		return -EINVAL;
	if (unlikely(!access_ok(buf, count)))
		return -EFAULT;
	...
	if (file->f_op->read)
		ret = file->f_op->read(file, buf, count, pos);
	else if (file->f_op->read_iter)
		ret = new_sync_read(file, buf, count, pos);
	else
		ret = -EINVAL;
```

顺序完全相同：能不能读 → 会不会读 → 地址合法吗 → 交给具体的实现。`read_iter` 是新一代的接口，能一次处理多块不连续的缓冲区。

## 5. 路径查找

`/bin/ls` 是这样找到的：从根目录开始，取出 `bin`，在根目录的孩子里找；找到后，再取出 `ls`，在 `bin` 的孩子里找。每次一段。

`.` 是自己，`..` 是上级。不以 `/` 开头的路径，从进程的当前目录开始找。

Linux 的 [`link_path_walk`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/fs/namei.c#L2589) 也是这样一段段走，每段调用 [`walk_component`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/fs/namei.c#L2276)。区别是每一段都先查缓存（[`lookup_fast`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/fs/namei.c#L1854)），没有再去硬盘读，并且要处理权限、符号链接和挂载点。

<p align="center">
<img src="../images/14-hard-disk.jpg" width="420" alt="拆开的笔记本硬盘"><br>
<sub>拆开的机械硬盘：数据在圆盘上，磁头悬在上方读写。硬盘只认识"第几块"，文件名、目录、权限，都是文件系统想出来的。<br>照片：Evan-Amos，<a href="https://creativecommons.org/licenses/by-sa/3.0">CC BY-SA 3.0</a>，<a href="https://commons.wikimedia.org/wiki/File:Laptop-hard-drive-exposed.jpg">来源</a></sub>
</p>


## 6. ramfs：最简单的文件系统

内容直接放在内存里，关机就没了。读就是 `memcpy`，关键是维护位置：

```c
    if (f->pos >= i->size)
        return 0;                           /* 0 = 读到文件末尾了 */
    n = MIN(n, i->size - f->pos);
    memcpy(buf, i->data + f->pos, n);
    f->pos += n;
    return n;
```

**返回 0 表示结束**，这是所有文件共同的约定。`cat` 就是一直读，直到得到 0。

写的时候可能放不下，那就申请一块两倍大的，把旧内容搬过去。

Linux 也有 ramfs，它的操作表 [`ramfs_file_operations`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/fs/ramfs/file-mmu.c#L41) 几乎全部使用通用函数，是学习文件系统最好的起点。

## 7. initramfs：根目录里的第一批文件

硬盘驱动可能存放在硬盘上，又是鸡和蛋的问题。解决办法是：引导程序把一个小压缩包和内核一起放进内存，内核把它解开当作最初的根目录，这个包叫 **initramfs**。

格式是 `cpio`，简单到可以手写解析。每个文件：

```text
[110 字节的头，全是十六进制文字] [文件名，补齐到 4 的倍数] [内容，补齐到 4 的倍数]
```

最后一个文件名叫 `TRAILER!!!`，表示结束。

Linux 的实现是 [`init/initramfs.c`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/init/initramfs.c#L287)，也在检查同样的 `070701` 开头。所以我们的内核和真正的 Linux，能用同一个包，第 17 课就会这么做。

## 8. 对照 Linux

| 迷你内核 | Linux 7.3.11 |
|---|---|
| `struct file` | [`struct file`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/include/linux/fs.h#L1257) |
| `struct inode` | [`struct inode`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/include/linux/fs.h#L762) |
| `struct dentry` | [`struct dentry`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/include/linux/dcache.h#L93) |
| `struct file_operations` | [`file_operations`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/include/linux/fs.h#L1921) |
| `sys_read` | [`SYSCALL_DEFINE3(read`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/fs/read_write.c#L725) |

还有一个我们没有的结构：`super_block`（[`定义`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/include/linux/fs/super_types.h#L142)），代表一整个已挂载的文件系统。因为 Linux 同时支持几十种，而且能挂在目录树的任何位置。

> 多出来的部分：权限检查；**页缓存**，读过的文件留在内存里，下次不用再读硬盘；真正的硬盘格式，第 19 课会用到 ext4。

## 9. 课后练习

```bash
./check.sh 14
```

1. 两个进程同时打开同一个文件，各读 10 字节，它们读到的内容一样吗？如果是 `fork` 之后父子各读 10 字节呢？
2. 给迷你内核的 `/dev` 加一个 `lucky` 设备，每次读都得到 `7\n`。提示：参考 `vfs_init` 里的 `/dev/console`，再想想怎么让 `cat` 能停下来。

<details>
<summary>参考答案</summary>

1. 各自打开时一样，因为有两个 `struct file`，位置各记各的。`fork` 之后不一样，父子共用同一个 `struct file`，后读的接着往下读。
2. `read` 函数第一次返回 2 个字节并把 `f->pos` 加 2；下次看到 `f->pos > 0` 就返回 0。只会返回数据、从不返回 0 的话，`cat` 就永远停不下来。

</details>

上一课：[第 13 课](../13_syscall/README.md) ｜ 下一课：[第 15 课 进程的一生](../15_process/README.md)
