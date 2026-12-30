u32 read_le32(const u8 *p)
{
    return p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24;
}

long lea_calc(long a, long b)
{
    long r;

    asm("lea 5(%1,%2,4), %0" : "=r"(r) : "r"(a), "r"(b));
    return r;
}

long raw_write(int fd, const void *buf, unsigned long n)
{
    long ret;

    asm volatile("syscall"
                 : "=a"(ret)
                 : "a"(1L), "D"((long)fd), "S"(buf), "d"(n)
                 : "rcx", "r11", "memory");
    return ret;
}
