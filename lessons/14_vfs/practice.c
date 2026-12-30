/* 第 14 课练习 */

/* 从路径里取出下一段，放进 name（保证放得下），返回剩下的部分；没有了返回 NULL。
 * "/bin//ls" 第一次得到 "bin"，把返回值再传进来得到 "ls"，再传一次返回 NULL */
const char *next_part(const char *path, char *name)
{
    TODO();
}

/* 8 个十六进制字符转成数字，大小写都可能出现。"0000001F" → 31 */
u32 hex8(const char *s)
{
    TODO();
}

/* cpio 里一个文件占多少字节：110 字节的头 + 文件名（namelen 已经包含结尾的 0），
 * 补齐到 4 的倍数；再加上内容，也补齐到 4 的倍数 */
u32 cpio_entry_size(u32 namelen, u32 filesize)
{
    TODO();
}
