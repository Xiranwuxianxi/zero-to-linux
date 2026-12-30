int fmt_uint(char *out, u64 v, int base)
{
    char tmp[65];
    int n = 0, len;

    do {
        tmp[n++] = "0123456789abcdef"[v % base];
        v /= base;
    } while (v);
    len = n;
    while (n)
        *out++ = tmp[--n];
    *out = 0;
    return len;
}

void mini_format(char *out, const char *fmt, const int *args)
{
    for (; *fmt; fmt++) {
        if (*fmt != '%') {
            *out++ = *fmt;
            continue;
        }
        fmt++;
        if (*fmt == 'd') {
            long v = *args++;

            if (v < 0) {
                *out++ = '-';
                v = -v;
            }
            out += fmt_uint(out, v, 10);
        } else {
            *out++ = *fmt;
        }
    }
    *out = 0;
}
