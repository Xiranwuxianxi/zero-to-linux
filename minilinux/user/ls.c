#include "ulib.h"
struct dirent64 { unsigned long ino; long off; unsigned short reclen; unsigned char type; char name[]; };
int main(int argc, char **argv)
{
    static char buf[1024];
    const char *path = argc > 1 ? argv[1] : ".";
    int fd = open(path, O_RDONLY, 0);
    ssize_t n;

    if (fd < 0) {
        dprintf(2, "ls: 没有 %s\n", path);
        return 1;
    }
    while ((n = getdents64(fd, buf, sizeof(buf))) > 0)
        for (ssize_t i = 0; i < n; ) {
            struct dirent64 *d = (struct dirent64 *)(buf + i);
            if (d->name[0] != '.')
                printf("%s%s\n", d->name, d->type == 4 ? "/" : "");     /* 4 = 目录 */
            i += d->reclen;
        }
    if (n < 0)
        printf("%s\n", path);       /* 不是目录，直接显示名字 */
    return 0;
}
