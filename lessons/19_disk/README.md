# 第 19 课：做成可启动的硬盘

上一课的系统住在内存里，关机后什么都不剩，而且要靠 QEMU 帮忙加载内核。本课做一块真正的硬盘镜像：自己启动，数据能保存。

## 1. 先看图

```text
扇区 0         1                          2048                          末尾
┌─────────┬──────────────────────┬──────────────────────────────┐
│ boot.img│ core.img             │ 分区 1：ext4                  │
│ +分区表  │ GRUB 主体，能读 ext4  │ /boot/vmlinuz、/bin、/etc ... │
└─────────┴──────────────────────┴──────────────────────────────┘
   │            ▲        │                    ▲
   └── 读取 ────┘        └── 读取内核和菜单 ───┘
```

## 2. 动手

```bash
cd /course/distro
./4-make-disk.sh            # 生成 /build/mylinux.img
./run.sh disk               # 从硬盘启动，会先看到 GRUB 菜单
```

进入系统后验证数据能保存：

```bash
echo "我还在" > /root/note
poweroff
```

再次 `./run.sh disk`，然后 `cat /root/note`。

<p align="center">
<img src="../images/19-grub.png" width="640" alt="GRUB 启动菜单"><br>
<sub>从我们做的硬盘启动时，QEMU 屏幕上的 GRUB 菜单（运行截图）。</sub>
</p>


## 3. 启动接力，这次全程没有外援

1. **BIOS** 读扇区 0，检查末尾的 `55 AA`，跳过去。和第 6 课的小实验一样。
2. **boot.img**（不到 446 字节）只会做一件事：把扇区 1 开始的 core.img 读进内存。
3. **core.img** 带着读硬盘、读分区表、读 ext4 的模块，所以能直接打开 `/boot/grub/grub.cfg`，显示菜单。
4. GRUB 把 `/boot/vmlinuz` 读进内存，附上内核参数，跳过去。
5. **内核**根据 `root=/dev/vda1` 挂载根文件系统，运行 `/sbin/init`。

[grub.cfg](../../distro/grub.cfg) 里的关键一行：

```text
linux /boot/vmlinuz root=/dev/vda1 rw console=tty0 console=ttyS0 quiet
```

`vda` 是第一块虚拟硬盘，`1` 是第一个分区，`rw` 表示可读可写。可以写多个 `console=`，消息会同时送到每一个，最后一个同时作为 `/dev/console`。

## 4. 分区表：16 个字节

很多教程让你用 `fdisk`，这里自己写，因为它真的很简单（[mkdisk.py](../../distro/mkdisk.py)）：

```python
entry = struct.pack("<B3sB3sII", 0x80, b"\xfe\xff\xff", 0x83, b"\xfe\xff\xff", start, sectors)
```

| 字段 | 值 | 意思 |
|---|---|---|
| B | `0x80` | 可启动 |
| 3s | `fe ff ff` | 旧式的磁头/柱面编号，早就不用了 |
| B | `0x83` | 类型：Linux |
| 3s | `fe ff ff` | 同上 |
| I | 2048 | 从第几个扇区开始 |
| I | | 一共多少扇区 |

`<` 表示小端。这种 MBR 分区表最多 4 个主分区、2 TB，新电脑改用 GPT。

## 5. ext4：真正的硬盘文件系统

第 14 课的 ramfs 用指针把一切串起来。硬盘上没有指针，只有**块号**：

| 结构 | 作用 | 源码 |
|---|---|---|
| 超级块 | 总说明：多少块、块多大、什么特性 | [`ext4_super_block`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/fs/ext4/ext4.h#L1369) |
| 块组描述符 | 硬盘分成很多组，每组的位图和 inode 表在哪 | [`ext4_group_desc`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/fs/ext4/ext4.h#L402) |
| inode | 一个文件：大小、权限、内容在哪些块 | [`ext4_inode`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/fs/ext4/ext4.h#L794) |
| 目录 | 一种特殊的文件，内容是"名字 → inode 编号" | |

**断电了怎么办？** 新建一个文件要改好几处，改到一半断电，就会前后矛盾。ext4 的办法是**日志**：先把"我准备改什么"完整地写到日志区，再动手改。重启后看日志：写完整的就重做一遍，不完整的就当没发生过。

内核从超级块开始认识一块硬盘，对应 [`ext4_fill_super`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/fs/ext4/super.c#L5861)。

看看自己做的分区：

```bash
dumpe2fs -h /build/part.img | head -30
debugfs -R "ls -l /etc" /build/part.img
```

## 6. 放到别的机器上运行

镜像文件是标准的原始硬盘格式：

- **VirtualBox / VMware**：先转换格式，`qemu-img convert -O vmdk /build/mylinux.img /course/mylinux.vmdk`（课程镜像里没有这个命令时，先 `apt-get update && apt-get install -y qemu-utils`）。注意 `kernel.config` 只编译了 virtio 硬盘驱动，其他虚拟机的硬盘控制器不同，要加上对应的驱动，例如 AHCI 需要 `CONFIG_ATA=y`、`CONFIG_SATA_AHCI=y`、`CONFIG_SCSI=y`、`CONFIG_BLK_DEV_SD=y`，并把 `root=` 改成 `/dev/sda1`。
- **真机**：还需要对应的硬盘、USB、显卡驱动，以及 UEFI 引导。把镜像写到 U 盘会**清空整个 U 盘**，写错盘会毁掉数据，不确定时不要尝试。

这一节的步骤没有在课程环境里测试过，作为进阶方向给出。

## 7. 课后练习

1. 在 GRUB 菜单里选第二项 `emergency shell`。它和第一项差在哪？什么时候有用？
2. 把 `PART_MB` 设成 64 重新制作：`PART_MB=64 ./4-make-disk.sh`。在系统里用 `df -h` 确认。
3. 做一块不能启动的硬盘：把最后的 `55 AA` 改成别的，看 BIOS 怎么说。

<details>
<summary>参考答案</summary>

1. 用了 `init=/bin/sh`，跳过所有启动脚本，直接得到 shell。启动脚本写错、忘记密码时，用它进去修。
2. `df -h` 里 `/` 的大小约 60 MB，少的部分是文件系统自己的管理数据。
3. 显示 `Boot failed: not a bootable disk`，然后尝试其他启动设备。

</details>

上一课：[第 18 课](../18_userspace/README.md) ｜ 下一课：[第 20 课 改造内核](../20_extend_kernel/README.md)
