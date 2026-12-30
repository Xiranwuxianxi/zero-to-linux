/* 第 16 课练习：终端的行编辑 */

struct line {
    char buf[16];       /* 最多 15 个字符，留一个给结尾的 0 */
    int len;
    bool done;          /* 按过回车了 */
};

/* 收到一个按键 c：
 *   回车（'\r' 或 '\n'）：结尾补 0，done = true
 *   退格（127）：删掉最后一个字符；已经空了就什么都不做
 *   其他：加到末尾；满了就丢掉
 * 已经 done 的行不再接受输入 */
void line_input(struct line *l, char c)
{
    TODO();
}

/* 设备文件的 read 约定：内容是 data（共 size 字节），从 *pos 开始读，最多 n 字节。
 * 返回实际读了多少并移动 *pos；读完了返回 0。
 * 这就是 cat 能知道“文件结束”的原因 */
long read_from(char *buf, unsigned long n, long *pos, const char *data, long size)
{
    TODO();
}
