bool is_error(long r)
{
    return r < 0 && r >= -4095;
}

long libc_result(long r, int *err)
{
    if (!is_error(r))
        return r;
    *err = -r;
    return -1;
}

bool range_ok(u64 addr, u64 len)
{
    return addr + len >= addr && addr + len <= 0x7ffffffff000UL;
}

typedef long (*syscall_fn)(long, long);
long dispatch(const syscall_fn *table, u64 count, u64 nr, long a, long b)
{
    if (nr >= count || !table[nr])
        return -38;
    return table[nr](a, b);
}
