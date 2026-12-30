#include "ulib.h"

/* 程序真正的入口。内核把 argc、argv、envp 放在栈上，取出来交给 main。 */
asm(".globl _start\n"
    "_start:\n"
    "    xorl %ebp, %ebp\n"
    "    movq (%rsp), %rdi\n"               /* argc */
    "    leaq 8(%rsp), %rsi\n"              /* argv */
    "    leaq 16(%rsp,%rdi,8), %rdx\n"      /* envp = argv + argc + 1 */
    "    movq %rdx, environ(%rip)\n"
    "    call main\n"
    "    movl %eax, %edi\n"
    "    call exit\n");

char **environ;

/* 系统调用的约定：编号放 rax，参数依次放 rdi rsi rdx r10 r8，返回值在 rax。
 * syscall 指令会破坏 rcx 和 r11，要告诉编译器。 */
static long syscall4(long nr, long a, long b, long c, long d)
{
    long ret;
    register long r10 asm("r10") = d;
    asm volatile("syscall" : "=a"(ret) : "a"(nr), "D"(a), "S"(b), "d"(c), "r"(r10)
                 : "rcx", "r11", "memory");
    return ret;
}
#define SC(nr, a, b, c) syscall4(nr, (long)(a), (long)(b), (long)(c), 0)

ssize_t read(int fd, void *buf, size_t n)         { return SC(0, fd, buf, n); }
ssize_t write(int fd, const void *buf, size_t n)  { return SC(1, fd, buf, n); }
int  open(const char *path, int flags, int mode)  { return SC(2, path, flags, mode); }
int  close(int fd)                                { return SC(3, fd, 0, 0); }
int  pipe(int fds[2])                             { return SC(22, fds, 0, 0); }
int  dup2(int from, int to)                       { return SC(33, from, to, 0); }
int  getpid(void)                                 { return SC(39, 0, 0, 0); }
int  fork(void)                                   { return SC(57, 0, 0, 0); }
int  execve(const char *p, char *const a[], char *const e[]) { return SC(59, p, a, e); }
void exit(int code)                               { for (;;) SC(60, code, 0, 0); }
int  waitpid(int pid, int *status)                { return SC(61, pid, status, 0); }
int  uname(void *buf)                             { return SC(63, buf, 0, 0); }
int  getcwd(char *buf, size_t n)                  { return SC(79, buf, n, 0); }
int  chdir(const char *path)                      { return SC(80, path, 0, 0); }
int  mkdir(const char *path, int mode)            { return SC(83, path, mode, 0); }
int  power_off(void)        { return SC(169, 0xfee1dead, 672274793, 0x4321fedc); }
ssize_t getdents64(int fd, void *buf, size_t n)   { return SC(217, fd, buf, n); }
int  sleep_ms(long ms)
{
    long ts[2] = { ms / 1000, ms % 1000 * 1000000 };
    return SC(35, ts, 0, 0);
}
void *sbrk(long n)
{
    long old = SC(12, 0, 0, 0);
    return SC(12, old + n, 0, 0) == old + n ? (void *)old : NULL;
}

/* 编译器有时会自己生成对这两个函数的调用，所以必须提供 */
void *memset(void *d, int c, size_t n)
{
    for (volatile char *p = d; n--; )
        *p++ = c;
    return d;
}
void *memcpy(void *d, const void *s, size_t n)
{
    const char *q = s;
    for (volatile char *p = d; n--; )
        *p++ = *q++;
    return d;
}
size_t strlen(const char *s)
{
    size_t n = 0;
    while (s[n])
        n++;
    return n;
}
int strcmp(const char *a, const char *b)
{
    while (*a && *a == *b)
        a++, b++;
    return (unsigned char)*a - (unsigned char)*b;
}
int atoi(const char *s)
{
    int v = 0;
    while (*s >= '0' && *s <= '9')
        v = v * 10 + *s++ - '0';
    return v;
}

static void vprint(int fd, const char *fmt, __builtin_va_list ap)
{
    char buf[512];
    int n = 0;
#define PUT(c) do { if (n < (int)sizeof(buf)) buf[n++] = (c); } while (0)
    for (; *fmt; fmt++) {
        if (*fmt != '%') {
            PUT(*fmt);
            continue;
        }
        fmt++;
        if (*fmt == 's') {
            for (const char *s = __builtin_va_arg(ap, const char *); *s; s++)
                PUT(*s);
        } else if (*fmt == 'd' || *fmt == 'x') {
            int base = *fmt == 'd' ? 10 : 16, k = 0, v = __builtin_va_arg(ap, int);
            unsigned u = v;
            char tmp[12];
            if (base == 10 && v < 0) {
                PUT('-');
                u = -u;
            }
            do {
                tmp[k++] = "0123456789abcdef"[u % base];
                u /= base;
            } while (u);
            while (k)
                PUT(tmp[--k]);
        } else if (*fmt == 'c') {
            PUT(__builtin_va_arg(ap, int));
        } else {
            PUT(*fmt);
        }
    }
    write(fd, buf, n);
}
void printf(const char *fmt, ...)
{
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    vprint(1, fmt, ap);
    __builtin_va_end(ap);
}
void dprintf(int fd, const char *fmt, ...)
{
    __builtin_va_list ap;
    __builtin_va_start(ap, fmt);
    vprint(fd, fmt, ap);
    __builtin_va_end(ap);
}

int readline(int fd, char *buf, int n)
{
    int i = 0;
    char c;

    for (;;) {
        ssize_t r = read(fd, &c, 1);
        if (r <= 0 && i == 0)
            return -1;
        if (r <= 0 || c == '\n')
            break;
        if (i < n - 1)
            buf[i++] = c;
    }
    buf[i] = 0;
    return i;
}
