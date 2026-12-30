/* 第 7 课练习：自己写 printk 最核心的部分 */

/* 把 v 按 base 进制写进 out（以 0 结尾），返回字符个数。
 * 提示：v % base 得到的是最低位，所以要倒过来。别忘了 v 等于 0 的情况 */
int fmt_uint(char *out, u64 v, int base)
{
    TODO();
}

/* 处理格式串里的 %d 和 %%，其余字符照抄。args 是依次要填进去的整数（可能是负数） */
void mini_format(char *out, const char *fmt, const int *args)
{
    TODO();
}
