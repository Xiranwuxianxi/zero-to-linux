/* 练习检查工具，不用看懂。每个检查在单独的子进程里跑，写错了也不会影响别的检查。 */
#pragma once
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;

#define TODO() _exit(77)        /* 还没写 */

static int checks_failed __attribute__((unused));

#define EXPECT(got, want) do {                                                          \
        long long g_ = (long long)(got), w_ = (long long)(want);                        \
        if (g_ != w_) {                                                                 \
            printf("    %s\n      得到 %lld (0x%llx)，应该是 %lld (0x%llx)\n",          \
                   #got, g_, g_, w_, w_);                                               \
            fflush(stdout);                                                             \
            _exit(1);                                                                   \
        }                                                                               \
    } while (0)
#define EXPECT_STR(got, want) do {                                                      \
        const char *g_ = (got), *w_ = (want);                                           \
        if (strcmp(g_, w_)) {                                                           \
            printf("    %s\n      得到 \"%s\"，应该是 \"%s\"\n", #got, g_, w_);         \
            fflush(stdout);                                                             \
            _exit(1);                                                                   \
        }                                                                               \
    } while (0)

static inline void run_check(void (*fn)(void), const char *name)
{
    int st;

    fflush(stdout);
    pid_t pid = fork();
    if (pid == 0) {
        alarm(5);               /* 死循环最多等 5 秒 */
        fn();
        fflush(stdout);
        _exit(0);
    }
    waitpid(pid, &st, 0);
    if (WIFSIGNALED(st))
        printf("[出错了] %s：%s\n", name, WTERMSIG(st) == SIGALRM ? "超时，可能是死循环" : strsignal(WTERMSIG(st)));
    else if (WEXITSTATUS(st) == 77)
        printf("[还没写] %s\n", name);
    else
        printf(WEXITSTATUS(st) ? "[未通过] %s\n" : "[通过] %s\n", name);
    if (!WIFEXITED(st) || WEXITSTATUS(st))
        checks_failed = 1;
}
#define CHECK(fn) run_check(check_##fn, #fn)
