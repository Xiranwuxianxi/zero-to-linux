/* 第 7 课：格式化输出。支持 %d %u %x %p %s %c %%，以及 l（64 位）、宽度和补零。 */
#include "kernel.h"

typedef __builtin_va_list va_list;
#define va_start(ap, last) __builtin_va_start(ap, last)
#define va_arg(ap, type)   __builtin_va_arg(ap, type)
#define va_end(ap)         __builtin_va_end(ap)

struct out { char *buf; size_t size, len; };

static void put(struct out *o, char c)
{
    if (o->len + 1 < o->size)   /* 留一个位置给结尾的 0 */
        o->buf[o->len] = c;
    o->len++;
}

/* 把整数 v 按 base 进制转成字符。先得到的是最低位，所以存起来倒着输出。 */
static void put_num(struct out *o, u64 v, int base, int width, char pad, bool neg)
{
    char tmp[24];
    int n = 0;

    do {
        tmp[n++] = "0123456789abcdef"[v % base];
        v /= base;
    } while (v);
    if (neg)
        tmp[n++] = '-';
    while (width-- > n)
        put(o, pad);
    while (n)
        put(o, tmp[--n]);
}

static int vsnprintf(char *buf, size_t size, const char *fmt, va_list ap)
{
    struct out o = { buf, size, 0 };

    for (; *fmt; fmt++) {
        if (*fmt != '%') {
            put(&o, *fmt);
            continue;
        }
        char pad = ' ';
        int width = 0;
        bool is_long = false, left = false;

        fmt++;
        if (*fmt == '-')
            left = true, fmt++;
        if (*fmt == '0')
            pad = '0', fmt++;
        while (*fmt >= '0' && *fmt <= '9')
            width = width * 10 + (*fmt++ - '0');
        while (*fmt == 'l' || *fmt == 'z')
            is_long = true, fmt++;

        switch (*fmt) {
        case 'd': {
            s64 v = is_long ? va_arg(ap, s64) : va_arg(ap, int);
            put_num(&o, v < 0 ? -(u64)v : (u64)v, 10, width, pad, v < 0);
            break;
        }
        case 'u':
            put_num(&o, is_long ? va_arg(ap, u64) : va_arg(ap, u32), 10, width, pad, false);
            break;
        case 'x':
            put_num(&o, is_long ? va_arg(ap, u64) : va_arg(ap, u32), 16, width, pad, false);
            break;
        case 'p':
            put(&o, '0'), put(&o, 'x');
            put_num(&o, (u64)va_arg(ap, void *), 16, 16, '0', false);
            break;
        case 'c':
            put(&o, va_arg(ap, int));
            break;
        case 's': {
            const char *s = va_arg(ap, const char *);
            int n;
            if (!s)
                s = "(null)";
            n = strlen(s);
            for (int i = n; !left && i < width; i++)
                put(&o, ' ');
            while (*s)
                put(&o, *s++);
            for (int i = n; left && i < width; i++)
                put(&o, ' ');
            break;
        }
        default:
            put(&o, *fmt);      /* %% 走这里 */
        }
    }
    if (size)
        buf[MIN(o.len, size - 1)] = 0;
    return o.len;
}

int snprintf(char *buf, size_t n, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int len = vsnprintf(buf, n, fmt, ap);
    va_end(ap);
    return len;
}

int printk(const char *fmt, ...)
{
    char buf[256];
    va_list ap;
    va_start(ap, fmt);
    int len = vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);

    /* 关中断再输出，免得一行打到一半被别人插进来 */
    u64 flags = local_irq_save();
    console_write(buf, MIN((size_t)len, sizeof(buf) - 1));
    local_irq_restore(flags);
    return len;
}

/* 出了无法恢复的错：说明原因，然后停机 */
void panic(const char *fmt, ...)
{
    char buf[256];
    va_list ap;
    local_irq_disable();
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    printk("\n*** 内核恐慌 (kernel panic): %s\n", buf);
    for (;;)
        asm volatile("hlt");
}
