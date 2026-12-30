/* 第 15 课练习。这次用真正的 Linux 系统调用：fork、waitpid、pipe、dup2、execve */
#include <elf.h>

/* 创建一个子进程，让它以 code 退出；父进程等它结束，返回它的退出码 */
int child_exit_code(int code)
{
    TODO();
}

/* 运行 argv[0] 这个程序，把它的标准输出收进 buf（最多 size-1 字节，结尾补 0），返回长度。
 * 步骤：pipe → fork → 子进程 dup2 到 1 号并 execve → 父进程关掉写的一端，一直读到 0 */
int run_and_capture(char *const argv[], char *buf, int size)
{
    TODO();
}

/* data 是一个 ELF 文件的内容。不是 64 位 ELF 返回 -1，否则返回要装入内存的段（PT_LOAD）有几个。
 * 可以用 elf.h 里的 Elf64_Ehdr 和 Elf64_Phdr */
int count_load_segments(const void *data)
{
    TODO();
}
