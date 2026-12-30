# 第 21 课：网络——一个数据包的旅程

网络是内核里最大的框架之一。迷你内核没有实现它，本课在自己搭建的系统上观察，并跟着源码走一遍主线。

## 1. 先看图

```mermaid
flowchart TB
    A["程序：write(sock, &quot;GET /&quot;)"] --> S[socket 层]
    S --> T[TCP：编号、确认、重传]
    T --> I[IP：填地址，决定往哪走]
    I --> D[网卡驱动：交给硬件]
    D ==> W((网线)) ==> D2[对方的网卡驱动]
    D2 --> I2[IP] --> T2[TCP：排好顺序] --> S2[socket] --> A2["对方程序：read()"]
```

每一层只管自己的事，在数据前面加一个自己的**头部**，然后交给下一层。到了对面，再一层层拆开。像寄快递：信装进信封，信封装进箱子。

## 2. 具体例子

启动第 18 或 19 课做的系统：

```bash
cd /course/distro && ./run.sh rootfs
```

```bash
ip addr show eth0                       # 自己的地址
ip route                                # 往外走的路
ping -c 2 10.0.2.2                      # 虚拟路由器
mkdir -p /root/www
echo '<h1>My Linux</h1>' > /root/www/index.html
httpd -h /root/www                      # 启动网页服务
```

现在在 **Windows 的浏览器**里打开 http://127.0.0.1:8080 。
这个网页来自你编译的内核、你组装的系统，浏览器和它之间的每个字节，都经过下面要讲的代码。

## 3. 每一层解决一个问题

| 层 | 问题 | 办法 |
|---|---|---|
| 链路层 | 同一个网络里，交给哪块网卡 | MAC 地址 |
| IP | 全世界这么多机器，怎么找到 | IP 地址和路由表 |
| TCP | 包会丢、会乱序、会重复 | 给每个字节编号，收到要确认，没确认就重发 |
| 端口 | 一台机器上有很多程序 | 0-65535 的编号 |

TCP 连接前要**三次握手**：

```text
客户端 → 服务器：SYN，我的编号从 x 开始
服务器 → 客户端：SYN+ACK，收到，我的编号从 y 开始
客户端 → 服务器：ACK，收到
```

为什么是三次？双方都要确认"我说的你听得到"，并交换起始编号。两次的话，服务器不知道自己的话对方有没有听见。

## 4. socket 也是文件

`socket()` 返回的是文件描述符，可以直接用 `read` 和 `write`，因为它也填了一张 `file_operations`。第 14 课的设计在这里再次发挥作用。

写一个最小的服务器：

```c
#include <arpa/inet.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

int main(void)
{
    int s = socket(AF_INET, SOCK_STREAM, 0);            /* TCP */
    struct sockaddr_in addr = {
        .sin_family = AF_INET,
        .sin_port   = htons(80),                        /* 网络用大端，要转换 */
    };                                                  /* 地址为 0：接受任何来源 */
    int on = 1;

    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));
    if (bind(s, (struct sockaddr *)&addr, sizeof(addr)) || listen(s, 16))
        return 1;
    for (;;) {
        int c = accept(s, NULL, NULL);                  /* 等一个人连进来 */
        char req[1024];
        const char *resp = "HTTP/1.0 200 OK\r\n\r\nHello from my own server!\n";

        if (c < 0)
            continue;
        if (read(c, req, sizeof(req)) > 0)
            write(c, resp, strlen(resp));
        close(c);
    }
}
```

代码在 [server.c](server.c)。静态编译，放进 `rootfs/bin`，重新打包，就能用浏览器访问它：

```bash
cd /course/distro && mkdir -p rootfs/bin
gcc -static -Wall -o rootfs/bin/myserver ../lessons/21_network/server.c
./3-make-rootfs.sh && ./run.sh rootfs
```

<p align="center">
<img src="../images/21-network-card.jpg" width="400" alt="以太网网卡"><br>
<sub>一块老式以太网网卡。挡板上有两种接口：圆形的接同轴电缆，方形的就是今天常见的网线口。中间那片大芯片负责收发数据包，驱动程序打交道的对象就是它。<br>照片：Nixdorf，<a href="https://creativecommons.org/licenses/by-sa/3.0/">CC BY-SA 3.0</a>，<a href="https://commons.wikimedia.org/wiki/File:Network_card.jpg">来源</a></sub>
</p>


## 5. 跟着源码走：发送

核心的数据结构是 [`struct sk_buff`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/include/linux/skbuff.h#L887)，代表一个数据包。它预留了头部的空间，每一层只是把开头的指针往前挪一点，填上自己的头，**不用搬动数据**。

| 步骤 | 函数 | 做什么 |
|---|---|---|
| 1 | [`sock_sendmsg`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/net/socket.c#L826) | 找到协议对应的操作表 |
| 2 | [`tcp_sendmsg_locked`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/net/ipv4/tcp.c#L1119) | 把用户数据抄进 sk_buff，排队 |
| 3 | [`tcp_write_xmit`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/net/ipv4/tcp_output.c#L2969) | 对方收得下多少，就发多少 |
| 4 | [`__tcp_transmit_skb`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/net/ipv4/tcp_output.c#L1536) | 填 TCP 头：编号、端口、校验和 |
| 5 | [`__ip_queue_xmit`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/net/ipv4/ip_output.c#L462) | 查路由，填 IP 头 |
| 6 | [`__dev_queue_xmit`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/net/core/dev.c#L4887) | 进入网卡的发送队列 |
| 7 | [`start_xmit`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/drivers/net/virtio_net.c#L3364) | 驱动把地址告诉网卡，网卡自己来取 |

## 6. 跟着源码走：接收

| 步骤 | 函数 | 做什么 |
|---|---|---|
| 1 | [`skb_recv_done`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/drivers/net/virtio_net.c#L2820) | 中断：有包来了，登记一下就返回 |
| 2 | [`net_rx_action`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/net/core/dev.c#L8097) | 稍后处理（下半部） |
| 3 | [`virtnet_poll`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/drivers/net/virtio_net.c#L3032) | 一口气取走一批包 |
| 4 | [`ip_rcv`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/net/ipv4/ip_input.c#L614) | 检查 IP 头，是不是给我的 |
| 5 | [`tcp_v4_rcv`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/net/ipv4/tcp_ipv4.c#L2118) | 按地址和端口找到对应的 socket |
| 6 | [`tcp_data_ready`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/net/ipv4/tcp_input.c#L5646) | 唤醒正在 `read` 的进程 |
| 7 | [`tcp_recvmsg`](https://github.com/gregkh/linux/blob/5e357b17c0c27529e0b1b9f1cf9abac3050b4d6f/net/ipv4/tcp.c#L2953) | 抄给用户 |

和第 16 课的键盘驱动对比：中断里做最少的事 → 放进缓冲区 → 唤醒等待的进程 → 进程来取。**形状完全一样**。

第 1 到第 3 步叫 **NAPI**。每来一个包就中断一次，流量大时 CPU 会忙于应付中断。所以第一个包用中断通知，然后关掉中断，改为主动一批批地取，取空了再打开中断。忙的时候轮询，闲的时候中断，两全其美。

## 7. 课后练习

1. 在系统里分别运行 `ping` 和 `wget`，它们用的是同一种传输协议吗？
2. `myserver` 一次只能服务一个人。怎么用第 15 课的知识，让它同时服务很多人？
3. 在 `kernel.config` 里删掉 `CONFIG_INET=y` 会怎样？先猜，再试。

<details>
<summary>参考答案</summary>

1. 不是。`ping` 用 ICMP，直接在 IP 上面，没有端口；`wget` 用 TCP。
2. `accept` 之后 `fork`，子进程处理这个连接，父进程关掉 `c` 继续 `accept`。还要记得回收僵尸，最简单的是 `signal(SIGCHLD, SIG_IGN);`。
3. 仍然有 socket 接口（例如同一台机器内的 Unix socket），但没有 TCP/IP。`ip addr` 看不到 IPv4 地址，`udhcpc`、`ping`、`wget` 都会失败。

</details>

上一课：[第 20 课](../20_extend_kernel/README.md) ｜ 下一课：[第 22 课 毕业项目](../22_final/README.md)
