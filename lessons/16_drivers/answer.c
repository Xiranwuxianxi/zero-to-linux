struct line {
    char buf[16];
    int len;
    bool done;
};

void line_input(struct line *l, char c)
{
    if (l->done)
        return;
    if (c == '\r' || c == '\n') {
        l->buf[l->len] = 0;
        l->done = true;
    } else if (c == 127) {
        if (l->len)
            l->len--;
    } else if (l->len < 15) {
        l->buf[l->len++] = c;
    }
}

long read_from(char *buf, unsigned long n, long *pos, const char *data, long size)
{
    if (*pos >= size)
        return 0;
    if (n > (unsigned long)(size - *pos))
        n = size - *pos;
    memcpy(buf, data + *pos, n);
    *pos += n;
    return n;
}
