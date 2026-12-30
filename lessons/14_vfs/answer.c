const char *next_part(const char *path, char *name)
{
    while (*path == '/')
        path++;
    if (!*path)
        return NULL;
    while (*path && *path != '/')
        *name++ = *path++;
    *name = 0;
    return path;
}

u32 hex8(const char *s)
{
    u32 v = 0;

    for (int i = 0; i < 8; i++) {
        char c = s[i];
        int d = c <= '9' ? c - '0' : (c | 32) - 'a' + 10;

        v = v << 4 | d;
    }
    return v;
}

u32 cpio_entry_size(u32 namelen, u32 filesize)
{
    return ((110 + namelen + 3) & ~3u) + ((filesize + 3) & ~3u);
}
