"""自动检查：启动真正的 Linux，敲命令，看输出。由 run.sh 和 2-run-mini-userland.sh 调用。"""
import os
import sys
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "minilinux"))
from qemu_test import Qemu  # noqa: E402

MINI = [
    ("hello a b", "参数 2：b"),
    ("uname", "Linux 7.3.11-mylinux x86_64"),
    ("ls /bin | cat", "forktest"),
    ("echo one two > /x", None),
    ("cat /x | cat", "one two"),
    ("forktest", "forktest 全部完成"),
    ("poweroff", "Power down"),
]
FULL = [
    ("uname -r", "7.3.11-mylinux"),
    ("cat /etc/os-release | head -1", 'NAME="My Linux"'),
    ("ps | grep init", "init"),
    ("ip addr show eth0 | grep inet", "10.0.2.15"),
    ("ping -c 1 10.0.2.2 | tail -2", "0% packet loss"),
    ("my-hello from-real-linux", "参数 1：from-real-linux"),
    ("mkdir -p /root/www && echo it-works > /root/www/index.html && httpd -h /root/www", None),
    ("wget -q -O - http://127.0.0.1/", "it-works"),
]
MODULE = [
    ("insmod /lib/modules/hello.ko && cat /dev/hello", "来自内核模块"),
    ("echo changed > /dev/hello; cat /dev/hello", "\nchanged"),
    ("rmmod hello; dmesg | tail -1", "模块已卸载"),
]


def main():
    mode, cmd = sys.argv[1], sys.argv[2:]
    build = os.environ.get("BUILD", "/build")
    prompt = "$ " if mode == "mini" else "# "
    steps = list(MINI if mode == "mini" else FULL)
    if mode != "mini":
        if os.path.exists(build + "/rootfs/lib/modules/hello.ko"):
            steps += MODULE
        if os.path.exists(build + "/rootfs/usr/bin/syscall-test"):
            steps.append(("syscall-test", "内核算出来：42"))
        if mode == "disk":
            steps += [("mount | grep ' / '", "ext4"), ("echo saved > /root/keep; sync", None)]
        steps.append(("poweroff", "Power down"))
    q, bad = Qemu(cmd), ""
    if not q.wait("Linux" if mode == "mini" else "root@mylinux", timeout=1 if mode == "mini" else 50) and mode != "mini":
        bad = "没有等到登录提示"
    elif not q.wait(prompt, timeout=50):
        bad = "没有等到提示符"
    for line, want in [] if bad else steps:
        start = len(q.text())
        q.send(line)
        ok = q.wait(want, start + len(line)) if want else True
        if ok and line != "poweroff":
            ok = q.wait(prompt, start + len(line))
        if not ok:
            bad = f"命令 {line!r} 之后没有看到 {want!r}"
            break
    try:
        q.p.wait(5 if not bad else 0.1)
    except Exception:
        q.p.kill()
    time.sleep(0.2)
    if bad or os.environ.get("V"):
        print(q.text()[-6000:])
    print(f"[未通过] {bad}" if bad else f"{mode}：通过")
    sys.exit(bool(bad))


main()
