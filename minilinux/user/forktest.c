/* 检查 fork、写时复制、退出状态、管道、堆，以及“坏程序不会拖垮内核”。 */
#include "ulib.h"

static int shared = 100;

int main(void)
{
    int status = 0, fds[2];
    int pid = fork();

    if (pid == 0) {
        shared = 200;           /* 只改到自己那一份 */
        printf("子进程：shared=%d\n", shared);
        exit(7);
    }
    waitpid(pid, &status);
    printf("父进程：shared=%d，子进程退出码 %d\n", shared, status >> 8);

    pipe(fds);
    if (fork() == 0) {
        close(fds[0]);
        for (int i = 0; i < 1000; i++)
            write(fds[1], "0123456789", 10);
        exit(0);
    }
    close(fds[1]);
    char buf[100];
    long total = 0, n;
    while ((n = read(fds[0], buf, sizeof(buf))) > 0)
        total += n;
    close(fds[0]);
    waitpid(-1, NULL);
    printf("管道收到 %d 字节\n", (int)total);

    char *heap = sbrk(100000);
    int zero = 1;
    for (int i = 0; i < 100000; i++)
        zero &= heap[i] == 0;
    heap[99999] = 1;
    printf("堆：%s\n", zero ? "新内存全是 0" : "有脏数据！");

    if (fork() == 0) {
        *(volatile int *)0 = 1; /* 写空指针 */
        exit(0);
    }
    waitpid(-1, &status);
    printf("写空指针的子进程被结束，状态 %d\n", status);

    for (int i = 0; i < 200; i++) {
        pid = fork();
        if (pid == 0)
            exit(0);
        if (pid < 0)
            break;
        waitpid(pid, NULL);
    }
    printf("连续 fork 200 次：%s\n", pid > 0 ? "成功" : "失败");
    printf("forktest 全部完成\n");
    if (getpid() == 1)
        power_off();
    return 0;
}
