#include "ulib.h"
int main(int argc, char **argv)
{
    printf("你好，我是 pid %d\n", getpid());
    for (int i = 1; i < argc; i++)
        printf("  参数 %d：%s\n", i, argv[i]);
    return 0;
}
