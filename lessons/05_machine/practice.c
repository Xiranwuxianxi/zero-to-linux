/* 第 5 课练习 */

/* p 指向 4 个字节，按小端拼成一个整数：最低的字节在最前面 */
u32 read_le32(const u8 *p)
{
    TODO();
}

/* 用一条 lea 指令算 a + b*4 + 5。
 * 格式参考讲义：asm("lea 5(%1,%2,4), %0" : 输出 : 输入); */
long lea_calc(long a, long b)
{
    TODO();
}

/* 不用标准库，直接用 syscall 指令向 fd 写 n 个字节，返回内核给的结果。
 * 编号 1 = write，放 rax；三个参数依次放 rdi、rsi、rdx；
 * 不要忘了告诉编译器 rcx、r11 和内存会被改动 */
long raw_write(int fd, const void *buf, unsigned long n)
{
    TODO();
}
