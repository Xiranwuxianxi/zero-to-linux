#include "ulib.h"
static char buf[1024];
static int copy(int fd)
{
    ssize_t n;
    while ((n = read(fd, buf, sizeof(buf))) > 0)
        if (write(1, buf, n) != n)
            return 1;
    return n < 0;
}
int main(int argc, char **argv)
{
    int bad = 0;
    if (argc == 1)
        return copy(0);
    for (int i = 1; i < argc; i++) {
        int fd = open(argv[i], O_RDONLY, 0);
        if (fd < 0 || copy(fd)) {
            dprintf(2, "cat: 读不了 %s\n", argv[i]);
            bad = 1;
        }
        if (fd >= 0)
            close(fd);
    }
    return bad;
}
