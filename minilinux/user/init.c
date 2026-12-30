/* 1 号进程：启动 shell；shell 退出就再启动一个；顺便收掉所有孤儿。 */
#include "ulib.h"

int main(void)
{
    char *argv[] = { "sh", NULL };

    /* 在真正的 Linux 上，设备文件要先挂载 devtmpfs 才有，标准输入输出可能还没打开 */
    printf("init：pid=%d，启动 shell\n", getpid());
    for (;;) {
        int sh = fork();

        if (sh == 0) {
            execve("/bin/sh", argv, environ);
            printf("init：启动不了 /bin/sh\n");
            exit(127);
        }
        while (waitpid(-1, NULL) != sh)
            ;
        printf("init：shell 退出了，重新启动\n");
        sleep_ms(200);
    }
}
