"""启动 QEMU，发送命令，检查输出。用法：python3 qemu_test.py 课号 qemu命令..."""
import os, re, subprocess, sys, threading, time

EXPECT = {
    6: ["Hello from my kernel!"],
    7: ["十进制 42，负数 -7，十六进制 0xff", "补零 [00042]，字符串 [abc   ]，字符 Z", "0xffffffff8"],
    8: ["断点：ip=", "断点处理完", "过了 3 秒"],
    9: ["内存：可用 1", "一页不少", "相差 32 字节", "拿到同一块"],
    10: ["0x400000：我是 A", "0x400000：我是 B", "还没有", "返回 0，越界的地址返回 -14"],
    11: ["worker-a：权重 1024", "worker-b：权重 2048"],
    12: ["丢了一些", "加锁：应该是 400000，实际 400000\n"],
    13: ["你好，我在用户态", "一般保护错误，已结束", "内核还活着"],
    14: ["来自 initramfs", "写进去的内容", "写 /dev/console 就是写屏幕", "错误码 -2"],
    15: ["子进程：shared=200", "父进程：shared=100，子进程退出码 7", "管道收到 10000 字节",
         "新内存全是 0", "缺页，已结束", "状态 11", "200 次：成功", "全部完成"],
}
# 第 16 课以后：像人一样敲命令，每条命令后面是应该看到的内容
SHELL = [
    ("hello a b", "参数 2：b"),
    ("ls /", "hello.txt"),
    ("echo one two > /tmp/x", None),
    ("echo three >> /tmp/x", None),
    ("cat /tmp/x | cat", "one two\nthree"),
    ("cat < /tmp/x", "one two\nthree"),
    ("mkdir /tmp/d", None),
    ("cd /tmp/d", "/tmp/d $"),
    ("cd /", None),
    ("nosuch", "找不到命令 nosuch"),
    ("cat /proc/tasks", "init"),
    ("cat /proc/meminfo", "MemFree"),
    ("sleep 1 &", None),
    ("uname", "x86_64"),
    ("forktest", "forktest 全部完成"),
    ("exit", "重新启动"),
    ("poweroff", "关机"),
]


class Qemu:
    def __init__(self, cmd):
        self.p = subprocess.Popen(cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        self.out = b""
        threading.Thread(target=self._pump, daemon=True).start()

    def _pump(self):
        while True:
            b = os.read(self.p.stdout.fileno(), 4096)
            if not b:
                return
            self.out += b

    def text(self):
        return re.sub(r"\x1b\[[0-9;?]*[A-Za-z]", "", self.out.decode("utf-8", "replace")).replace("\r", "")

    def wait(self, want, start=0, timeout=20):
        end = time.time() + timeout
        while time.time() < end:
            if want in self.text()[start:]:
                return True
            if self.p.poll() is not None:
                time.sleep(0.2)
                return want in self.text()[start:]
            time.sleep(0.05)
        return False

    def send(self, line):
        self.p.stdin.write(line.encode() + b"\r")
        self.p.stdin.flush()


def main():
    lesson, cmd = int(sys.argv[1]), sys.argv[2:]
    q, bad = Qemu(cmd), []
    if lesson <= 15:
        try:
            q.p.wait(40)
        except subprocess.TimeoutExpired:
            bad.append("40 秒内没有结束")
        time.sleep(0.2)
        bad += [f"没有看到：{s!r}" for s in EXPECT[lesson] if s not in q.text()]
        if lesson == 11 and not bad:
            a, b = (int(x) for x in re.findall(r"用了 (\d+) 个", q.text())[:2])
            if not 1.6 < max(a, b) / min(a, b) < 2.4:
                bad.append(f"CPU 时间比例不对：{a} 和 {b}，应该接近 1:2")
    else:
        if not q.wait("$ "):
            bad.append("没有等到 shell 提示符")
        for line, want in [] if bad else SHELL:
            start = len(q.text())
            q.send(line)
            ok = q.wait(want, start + len(line)) if want else True
            if ok and line != "poweroff":
                ok = q.wait("$ ", start + len(line))
            if not ok:
                bad.append(f"命令 {line!r} 之后没有看到 {want!r}")
                break
    if q.p.poll() is None:
        try:
            q.p.wait(3)
        except subprocess.TimeoutExpired:
            q.p.kill()
    if bad or "-v" in os.environ.get("V", ""):
        print(q.text()[-3000:])
    for b in bad:
        print("[未通过]", b)
    print(f"第 {lesson} 课：{'未通过' if bad else '通过'}")
    sys.exit(bool(bad))


if __name__ == "__main__":
    main()
