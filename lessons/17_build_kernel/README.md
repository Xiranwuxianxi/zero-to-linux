# 第 17 课：编译真正的 Linux 7.3.11

迷你内核写完了，现在换上真家伙。本课目标：亲手编译 Linux 7.3.11，并让它运行你在第二部分写的 shell。

## 1. 先看图

```mermaid
flowchart LR
    S[源码<br/>固定版本] --> C[.config<br/>要哪些功能]
    C --> M[make] --> V[vmlinux<br/>完整的内核] --> B[bzImage<br/>压缩过的，用来启动]
    C --> K[*.ko<br/>可加载模块]
    B --> Q[QEMU]
    I[initramfs<br/>你写的 init 和 shell] --> Q
```

## 2. 源码放在哪

读代码用云端链接就够了，但编译必须有完整的源码。脚本会把它下载到 Docker 卷 `linux-build` 里，**不会出现在课程文件夹**。以后想清理，在 Windows 终端运行 `docker volume rm linux-build` 即可。

需要约 300 MB 下载，编译后总共占用约 3 GB。

## 3. 动手

```bash
cd /course/distro
./1-build-kernel.sh         # 16 核的机器大约 3 分钟，4 核要 10 分钟以上
./2-run-mini-userland.sh    # 用刚编译的内核，运行你写的 init 和 shell
```

在出现的提示符里试试：

```text
/ $ uname
Linux 7.3.11-mylinux x86_64
/ $ hello from linux
/ $ forktest
/ $ poweroff
```

同样的 `init` 和 `sh`，一个字节都没改。它们不知道下面换了一个有几千万行代码的内核，因为系统调用的编号和约定完全相同。**接口稳定，实现可以随便换**，这是第 13 课那条线的真正价值。

<p align="center">
<img src="../images/17-boot.png" width="640" alt="Linux 7.3.11 启动完成"><br>
<sub>我们编译的 Linux 7.3.11 启动到最后的画面（运行截图）。可以看到它释放启动时用的内存，再运行第一个程序。为了显示在 QEMU 的屏幕上，这次用的参数是 <code>console=tty0 rdinit=/bin/sh</code>。</sub>
</p>


## 4. 脚本在做什么

**① 取源码**

```bash
git clone -q --depth 1 -b "v$KERNEL_VERSION" ... "$KERNEL_GIT" "$SRC"
```

`--depth 1` 只取这一个版本，不要二十年的历史。之后核对提交编号，保证和讲义一致。

**② 配置**

Linux 有上万个开关，都定义在名为 `Kconfig` 的文件里。发行版会打开几千个，编译要很久。我们反过来，从最小配置出发，只加需要的：

```bash
make tinyconfig                     # 几乎什么都不要
merge_config.sh ... kernel.config   # 加上我们挑的
make olddefconfig                   # 其余的用默认值
```

请认真读一遍 [distro/kernel.config](../../distro/kernel.config)。每一组都对应前面的某一课，这份清单就是"一个能用的 Linux 需要哪些框架"的答案。

选项的值有三种：`y` 编进内核，`m` 编成模块，不设置就是不要。

有的选项依赖别的选项，条件不满足时会被**悄悄丢掉**，所以脚本最后逐条核对，没生效的会打印出来。网上教程里的选项也可能已经改名，例如旧教程写的 `PROC_SYSCTL`，在 7.3.11 里叫 `SYSCTL`，见 [`fs/proc/Kconfig:83`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/fs/proc/Kconfig#L83)。

想用菜单浏览全部选项，可以在 `/build/linux` 里运行 `make O=/build/out menuconfig`（需要先安装 `libncurses-dev`）。

**③ 编译**

```bash
make O="$OUT" -j"$(nproc)" bzImage modules
```

`-j` 表示同时开几个任务，`O=` 把产物放到别的目录，保持源码干净。

`bzImage` 是压缩过的内核，前面带一小段解压程序。启动时先解压自己，再跳到第 6 课见过的 `startup_64`。

## 5. 启动时内核在找什么

QEMU 用 `-append "console=ttyS0"` 传给内核一行文字，叫**内核参数**。这一句的意思是把打印送到第一个串口。

内核启动完成后，要找第一个用户程序。代码在 [`kernel_init`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/init/main.c#L1567)：

```c
	if (ramdisk_execute_command) {
		ret = run_init_process(ramdisk_execute_command);
		if (!ret)
			return 0;
		...
	}
	...
	if (!try_to_run_init_process("/sbin/init") ||
	    !try_to_run_init_process("/etc/init") ||
	    !try_to_run_init_process("/bin/init") ||
	    !try_to_run_init_process("/bin/sh"))
		return 0;

	panic("No working init found.  Try passing init= option to kernel. "
	      "See Linux Documentation/admin-guide/init.rst for guidance.");
```

先试 initramfs 里的 `/init`；再看内核参数里有没有用 `init=` 指定（省略的那一段）；都没有，就按顺序找硬盘上的几个位置，全都失败就 panic。`!try_...()` 是因为成功返回 0，取反之后为真，于是停在第一个成功的地方。

这段逻辑和迷你内核的 `run_init` 是同一件事。

## 6. 内核一启动就 panic？按顺序查

| 现象 | 多半是因为 |
|---|---|
| 什么输出都没有 | 没加 `console=ttyS0`，或没开 `SERIAL_8250_CONSOLE` |
| `No working init found` | initramfs 里没有 `/init`，或没有执行权限，或没开 `BINFMT_ELF` |
| `Attempted to kill init!` | init 退出了或崩溃了 |
| `Unable to mount root fs` | 没给 initramfs，硬盘驱动或文件系统也没编进去 |

去掉参数里的 `quiet`，可以看到完整的启动过程。

## 7. 课后练习

1. 去掉 `2-run-mini-userland.sh` 里的 `quiet` 再启动，从输出里找出：内存有多大，启动用了几秒。
2. 从 `kernel.config` 里删掉 `CONFIG_BINFMT_ELF=y`，重新编译并启动，会看到什么？（做完记得加回来）
3. 你写的 `cat /proc/tasks` 在这里为什么不行？

<details>
<summary>参考答案</summary>

1. 找 `Memory:` 开头的一行和 `Run /init as init process` 前面的时间。
2. 内核不认识 ELF 格式，运行不了任何编译出来的程序，最后报告找不到能用的 init。
3. 有两个原因：`/proc/tasks` 是迷你内核自己发明的；而且 Linux 的 `/proc` 需要先挂载，你的 `init` 没有做。下一课就来解决。

</details>

上一课：[第 16 课](../16_drivers/README.md) ｜ 下一课：[第 18 课 用户空间](../18_userspace/README.md)
