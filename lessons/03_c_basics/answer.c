int max3(int a, int b, int c)
{
    int m = a;

    if (b > m)
        m = b;
    if (c > m)
        m = c;
    return m;
}

int count_char(const char *s, char c)
{
    int n = 0;

    for (; *s; s++)
        if (*s == c)
            n++;
    return n;
}

void swap(int *a, int *b)
{
    int t = *a;

    *a = *b;
    *b = t;
}

int copy_string(char *dst, const char *src)
{
    int n = 0;

    while ((dst[n] = src[n]))
        n++;
    return n;
}

void reverse(int *a, int n)
{
    for (int i = 0, j = n - 1; i < j; i++, j--)
        swap(&a[i], &a[j]);
}
