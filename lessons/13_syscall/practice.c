/* 第 13 课练习 */

/* 内核用 -4095 到 -1 表示错误，其余都是正常结果。r 是错误吗？ */
bool is_error(long r)
{
    TODO();
}

/* 标准库的做法：出错时把正的错误码存进 *err，并返回 -1；否则原样返回 */
long libc_result(long r, int *err)
{
    TODO();
}

/* 用户给的一段地址 [addr, addr+len) 是否完全落在用户空间里？
 * 上限是 0x7ffffffff000。小心 addr + len 太大时会绕回 0 */
bool range_ok(u64 addr, u64 len)
{
    TODO();
}

/* 按编号查表调用。编号越界，或者表里是空指针，都返回 -38 */
typedef long (*syscall_fn)(long, long);
long dispatch(const syscall_fn *table, u64 count, u64 nr, long a, long b)
{
    TODO();
}
