#include <stdio.h>
#include <unistd.h>
#include <sys/syscall.h>

int main(void)
{
    long r = syscall(548, 40L, 2L);

    if (r < 0) {
        perror("mysum");        /* 用没改过的内核运行，会看到 Function not implemented */
        return 1;
    }
    printf("内核算出来：%ld\n", r);
    return 0;
}
