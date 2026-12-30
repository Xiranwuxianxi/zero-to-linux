# 第 2 课：命令行与 Shell

没用过命令行的人从这里开始。已经熟悉的，做完最后的练习就可以跳过。

## 1. 先看图

```mermaid
flowchart LR
    K[键盘] --> S[shell<br/>读一行，拆成单词] --> P[启动程序<br/>例如 /bin/ls]
    P --> O[屏幕]
    P -. 结束，告诉 shell 成功还是失败 .-> S
```

**shell** 就是一个循环：显示提示符 → 读一行 → 启动对应的程序 → 等它结束 → 再来。它本身也是普通程序，第 15 课会逐行讲怎么写一个。

<p align="center">
<img src="../images/02-vt100.jpg" width="420" alt="DEC VT100 终端"><br>
<sub>VT100，1978 年的真实"终端"：只有屏幕和键盘，计算机在别处。今天的终端窗口就是在模拟它，连控制光标和颜色的代码也沿用至今。<br>照片：Jason Scott，<a href="https://creativecommons.org/licenses/by/2.0">CC BY 2.0</a>，<a href="https://commons.wikimedia.org/wiki/File:DEC_VT100_terminal.jpg">来源</a></sub>
</p>


## 2. 一条命令的样子

```bash
ls -l /bin
```

按空格拆成三个单词：`ls` 是程序名；`-l` 是选项，表示"详细一点"；`/bin` 是参数，表示"看这个文件夹"。

提示符 `root@xxx:/course#` 的意思是：用户 root，在机器 xxx 上，当前位于 `/course`。

## 3. 文件和路径

Linux 只有一棵目录树，最顶上是 `/`，叫**根目录**。没有 C 盘、D 盘，别的硬盘会"挂"在某个目录下面。

| 写法 | 意思 |
|---|---|
| `/course/minilinux` | 绝对路径，从根目录开始数 |
| `minilinux/user` | 相对路径，从当前位置开始数 |
| `.` 和 `..` | 当前目录、上一级目录 |
| `~` | 自己的主目录 |

常用命令，建议一条一条敲一遍：

```bash
pwd                     # 我在哪
ls                      # 这里有什么
cd /tmp                 # 去 /tmp
mkdir play              # 新建文件夹
cd play
echo hello > a.txt      # 把 hello 写进文件（会覆盖原内容）
echo world >> a.txt     # 追加到末尾
cat a.txt               # 显示内容
cp a.txt b.txt          # 复制
mv b.txt c.txt          # 移动，也用来改名
rm c.txt                # 删除，没有回收站，小心
less /course/minilinux/kernel/sched.c   # 分页看长文件，按 q 退出
```

`#` 后面是注释，不会执行。

## 4. 三条默认的线路

每个程序启动时都接好了三条线，编号从 0 开始：

| 编号 | 名字 | 默认接到 |
|---|---|---|
| 0 | 标准输入 | 键盘 |
| 1 | 标准输出 | 屏幕 |
| 2 | 标准错误 | 屏幕 |

shell 可以在启动程序之前改接：

```bash
ls > list.txt           # 1 号改接到文件
sort < list.txt         # 0 号改接到文件
ls /nope 2> err.txt     # 2 号改接到文件
ls /bin | wc -l         # 左边的输出接到右边的输入，数一数有多少行
```

最后一行的 `|` 叫**管道**。`ls` 只管列名字，`wc` 只管数行数，谁也不知道对方存在，却能合作。"每个程序做好一件小事，再连起来"是 Unix 的核心想法。

## 5. 查找

写内核时，最常用的动作是"这个东西在哪定义的"：

```bash
cd /course/minilinux
grep -n "schedule" kernel/sched.c       # 在文件里找，-n 显示行号
grep -rn "wait_event" .                 # -r 连子文件夹一起找
find . -name "*.S"                      # 按文件名找
```

## 6. 脚本：把命令存成文件

```bash
#!/bin/bash
# 第一行说明用哪个程序来执行这个文件
set -e                          # 任何一步失败就停

name=$1                         # $1 = 第一个参数。等号两边不能有空格
if [ -z "$name" ]; then         # -z 判断是否为空。方括号里面两侧必须有空格
    echo "用法：$0 名字"
    exit 1                      # 0 表示成功，其他数字表示失败
fi

for i in 1 2 3; do
    echo "第 $i 次：你好，$name"
done
```

存成 `hi.sh`，然后：

```bash
chmod +x hi.sh                  # 允许执行
./hi.sh Linux                   # 当前目录的程序要写 ./
echo $?                         # 上一条命令的退出码
```

三个容易出错的地方：

- `name=$1` 是赋值；写成 `name = $1`，shell 会以为你要运行一个叫 `name` 的程序。
- 变量最好加引号写成 `"$name"`，否则里面有空格时会被拆成几个单词。
- `$(命令)` 表示"用这条命令的输出代替"，例如 `echo "今天是 $(date)"`。

## 7. make：只重做需要重做的

编译几十个文件时，不想每次全部重来。`make` 读一个叫 `Makefile` 的文件，它由一条条规则组成：

```make
hello: hello.c
	gcc -o hello hello.c
```

读作：要得到 `hello`，需要 `hello.c`；`hello.c` 比 `hello` 新的话，就执行下面这条命令。
命令前面必须是 **Tab**，不能是空格，这是新手最常踩的坑。

看一眼 [minilinux/Makefile](../../minilinux/Makefile)，里面有几个常见符号：`$@` 是目标的名字，`$<` 是第一个依赖，`$(变量)` 取变量的值。

## 8. 课后练习

1. `/bin` 里名字带 `zip` 的程序有几个？用一条命令回答。
2. 写一个脚本 `count.sh`，参数是文件夹，打印里面 `.c` 文件的总行数。
3. `ls /nope > out.txt` 之后，错误信息为什么还是出现在屏幕上？

<details>
<summary>参考答案</summary>

1. `ls /bin | grep -c zip`
2. ```bash
   #!/bin/bash
   dir=${1:-.}
   cat "$dir"/*.c | wc -l
   ```
   `${1:-.}` 的意思是：没给参数时用 `.`。
3. `>` 只改接了 1 号线，错误信息走 2 号线。要一起存，写 `> out.txt 2>&1`，意思是"2 号接到 1 号现在接的地方"。

</details>

上一课：[第 1 课](../01_what_is_linux/README.md) ｜ 下一课：[第 3 课 C 语言（上）](../03_c_basics/README.md)
